package org.esperware.ghidramcp;

import ghidra.app.cmd.data.CreateArrayCmd;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.app.cmd.function.DeleteFunctionCmd;
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.decompiler.util.FillOutStructureHelper;
import ghidra.app.util.cparser.C.CParser;
import ghidra.app.util.cparser.C.ParseException;
import ghidra.app.util.parser.FunctionSignatureParser;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressOverflowException;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.data.MutabilitySettingsDefinition;
import ghidra.program.model.data.Array;
import ghidra.program.model.data.BuiltInDataType;
import ghidra.program.model.data.CategoryPath;
import ghidra.program.model.data.DataType;
import ghidra.program.model.data.DataTypeConflictHandler;
import ghidra.program.model.data.DataTypeManager;
import ghidra.program.model.data.DataTypePath;
import ghidra.program.model.data.FunctionDefinition;
import ghidra.program.model.data.InvalidDataTypeException;
import ghidra.program.model.data.ParameterDefinition;
import ghidra.program.model.data.Pointer;
import ghidra.program.model.data.PointerDataType;
import ghidra.program.model.data.StandAloneDataTypeManager;
import ghidra.program.model.data.Structure;
import ghidra.program.model.data.TypeDef;
import ghidra.program.model.data.Union;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.FlowOverride;
import ghidra.program.model.listing.CodeUnit;
import ghidra.program.model.listing.CommentType;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.DataIterator;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.listing.FunctionSignature;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.ParameterImpl;
import ghidra.program.model.listing.Program;
import ghidra.program.model.listing.ReturnParameterImpl;
import ghidra.program.model.listing.Variable;
import ghidra.program.model.listing.VariableStorage;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.pcode.DynamicHash;
import ghidra.program.model.pcode.HighFunction;
import ghidra.program.model.pcode.HighFunctionDBUtil;
import ghidra.program.model.pcode.HighSymbol;
import ghidra.program.model.pcode.HighVariable;
import ghidra.program.model.pcode.PcodeOp;
import ghidra.program.model.scalar.Scalar;
import ghidra.program.model.symbol.Equate;
import ghidra.program.model.symbol.EquateTable;
import ghidra.program.model.symbol.RefType;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.ReferenceIterator;
import ghidra.program.model.symbol.SourceType;
import ghidra.program.model.symbol.Symbol;
import ghidra.util.data.DataTypeParser;
import ghidra.util.task.TaskMonitor;
import java.io.ByteArrayInputStream;
import java.math.BigInteger;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collection;
import java.util.Collections;
import java.util.EnumMap;
import java.util.HashMap;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Objects;
import java.util.Set;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** Write-enabled mutation service enforcing AccessMode, CAS version checks, transactions, and inverse ops. */
final class EditService {
    private static final int DECOMPILE_TIMEOUT_SEC = ProgramAnalyzer.DECOMPILE_TIMEOUT_SEC;
    private static final int MAX_BATCH_OPS = 50;
    private static final int MAX_AUTO_GLOBAL_REFS = 10;
    private static final Pattern SIG_NAME_PATTERN = Pattern.compile("^(.*?)\\b([A-Za-z_][A-Za-z0-9_]*)$");
    private static final List<String> EDIT_OPS = List.of(
            "create_function", "rename_function", "rename_var", "set_var_type",
            "rename_global", "set_global_type", "set_signature", "set_comment",
            "override_callsite", "set_function_flags", "manage_xref", "set_equate",
            "set_custom_signature", "set_union_field", "fix_code_unit", "set_flow_override");
    private static final Pattern PACKED_ATTRIBUTE =
            Pattern.compile("__attribute__\\s*\\(\\s*\\(\\s*(__packed__|packed)\\s*\\)\\s*\\)");
    private static final Pattern FUNCTION_POINTER_PATTERN = Pattern.compile("\\(\\s*\\*");

    private static final class AddTypesOnly extends DataTypeConflictHandler {
        private final Set<String> existingPaths;

        AddTypesOnly(Set<String> existingPaths) {
            this.existingPaths = existingPaths;
        }

        @Override
        public ConflictResult resolveConflict(DataType added, DataType existing) {
            if (existingPaths.contains(existing.getPathName())) {
                throw new ApiError("TYPE_EXISTS", "Type already exists: " + existing.getPathName(), null);
            }
            return ConflictResult.USE_EXISTING;
        }

        @Override
        public boolean shouldUpdate(DataType source, DataType existing) {
            return false;
        }

        @Override
        public DataTypeConflictHandler getSubsequentHandler() {
            return this;
        }
    }

    private final ProgramWorkspace ws;
    private final VersionStore store;
    /** Index of the edit being resolved or applied, -1 otherwise. Guarded by the workspace write lock. */
    private int editIndex = -1;

    EditService(ProgramWorkspace ws, VersionStore store) {
        this.ws = ws;
        this.store = store;
    }

    Map<String, Object> applyEdits(ApiError.AccessMode mode, String actor, Map<String, Object> args) throws Exception {
        requireWrite(mode);
        long expected = ApiError.reqLong(args, "expected_version", store.currentVersion());
        String reason = ApiError.optStr(args, "reason");
        List<Map<String, Object>> edits = ApiError.reqMapList(args, "edits", MAX_BATCH_OPS);
        for (int i = 0; i < edits.size(); i++) {
            Object kind = edits.get(i).get("op");
            if (!(kind instanceof String name) || !EDIT_OPS.contains(name)) {
                throw new ApiError("INVALID_ARGUMENT", (kind == null ? "Missing op" : "Unsupported edit op: " + kind)
                        + ("define_type".equals(kind) ? " (define_type is its own tool: call it before apply_edits)" : "")
                        + ". Each edit needs an op, one of " + String.join(", ", EDIT_OPS), null).atEdit(i, kind);
            }
        }

        return ws.withWriteLock(() -> {
            long current = store.currentVersion();
            if (expected != current) {
                throw new ApiError("STALE_VERSION",
                        "Version mismatch: expected " + expected + ", current is " + current, current);
            }
            return executeBatch("apply_edits", actor, reason, edits);
        });
    }

    /** Ghidra prints these in function headers, but its signature parser rejects them. */
    private static String stripCallingConvention(String signature) {
        return signature.replaceAll("\\b__(stdcall|cdecl|fastcall)\\b\\s*", "");
    }

    /** CParser silently ignores the GCC packed attribute, but honors #pragma pack. */
    private static String applyPacked(String cDecl) {
        String stripped = PACKED_ATTRIBUTE.matcher(cDecl).replaceAll(" ");
        return stripped.equals(cDecl) ? cDecl : "#pragma pack(push,1)\n" + stripped + "\n#pragma pack(pop)\n";
    }

    Map<String, Object> defineType(ApiError.AccessMode mode, String actor, Map<String, Object> args) throws Exception {
        requireWrite(mode);
        long expected = ApiError.reqLong(args, "expected_version", store.currentVersion());
        String cDecl = ApiError.reqStr(args, "c_declaration");
        String catText = ApiError.optStr(args, "category");
        String categoryPath = catText == null ? "/mcp" : (catText.startsWith("/") ? catText : "/" + catText);
        boolean replace = ApiError.optBool(args, "replace", false);
        String reason = ApiError.optStr(args, "reason");

        return ws.withWriteLock(() -> {
            long current = store.currentVersion();
            if (expected != current) {
                throw new ApiError("STALE_VERSION",
                        "Version mismatch: expected " + expected + ", current is " + current, current);
            }
            Program p = ws.program();
            DataTypeManager targetDtm = p.getDataTypeManager();
            List<DataType> parsedTypes = new ArrayList<>();
            try (StandAloneDataTypeManager tempDtm = new StandAloneDataTypeManager("mcp_parse")) {
                CParser parser = new CParser(tempDtm, true, new DataTypeManager[] {targetDtm});
                try {
                    parser.parse(new ByteArrayInputStream(applyPacked(cDecl).getBytes(StandardCharsets.UTF_8)));
                } catch (ParseException ex) {
                    // The parser appends every token it would have accepted; only the position helps.
                    String position = String.valueOf(ex.getMessage()).split("Was expecting", 2)[0].strip();
                    throw new ApiError("INVALID_TYPE_DECLARATION", "C parse failed: " + position, current);
                }
                if (!parser.didParseSucceed()) {
                    throw new ApiError("INVALID_TYPE_DECLARATION",
                            "C parse failed: " + parser.getParseMessages(), current);
                }
                Set<String> seenNames = new LinkedHashSet<>();
                for (Map<String, DataType> bucket : List.of(
                        parser.getComposites(), parser.getEnums(), parser.getTypes())) {
                    if (bucket == null) continue;
                    for (DataType dt : bucket.values()) {
                        if (dt != null && seenNames.add(dt.getPathName())) parsedTypes.add(dt);
                    }
                }
                if (parsedTypes.isEmpty() && parser.getLastDataType() != null
                        && !(parser.getLastDataType() instanceof BuiltInDataType)) {
                    parsedTypes.add(parser.getLastDataType());
                }
                if (parsedTypes.isEmpty()) {
                    throw new ApiError("INVALID_TYPE_DECLARATION", "No data type found in c_declaration", current);
                }

                CategoryPath cat;
                try {
                    cat = new CategoryPath(categoryPath);
                } catch (IllegalArgumentException ex) {
                    throw new ApiError("INVALID_ARGUMENT", "Invalid category '" + categoryPath + "': "
                            + ex.getMessage() + ". Use a path such as /mcp", current);
                }
                try (var tx = tempDtm.openTransaction("Set declaration category")) {
                    for (DataType dt : parsedTypes) {
                        if (dt.getDataTypeManager() == tempDtm) dt.setCategoryPath(cat);
                    }
                }
                List<Map<String, Object>> defined = new ArrayList<>();
                List<Map<String, Object>> inverseOps = new ArrayList<>();
                try {
                    return ws.runEdit(() -> {
                        Set<String> existingPaths = new HashSet<>();
                        targetDtm.getAllDataTypes().forEachRemaining(dt -> existingPaths.add(dt.getPathName()));
                        Set<String> replacedPaths = new LinkedHashSet<>();
                        List<DataType> candidates = new ArrayList<>(parsedTypes.size());
                        for (DataType dt : parsedTypes) {
                            DataType candidate = dt;
                            if (dt.getDataTypeManager() != tempDtm) {
                                candidate = dt.copy(targetDtm);
                                candidate.setCategoryPath(cat);
                            }
                            String destPath = candidate.getPathName();
                            if (!replace && existingPaths.contains(destPath)) {
                                throw new ApiError("TYPE_EXISTS", "Type already exists: " + destPath, current);
                            }
                            if (replace && existingPaths.contains(destPath)) {
                                replacedPaths.add(destPath);
                            }
                            candidates.add(candidate);
                        }

                        Map<String, Function> affectedFuncs = replace
                                ? findFunctionsReferencingTypes(p, replacedPaths, ProgramAnalyzer.MAX_REANALYSIS_EXTRA_FUNCS)
                                : Map.of();
                        Map<String, String> beforeCode = new LinkedHashMap<>();
                        for (Map.Entry<String, Function> e : affectedFuncs.entrySet()) {
                            var d = ws.decompileCached(e.getValue(), DECOMPILE_TIMEOUT_SEC);
                            beforeCode.put(e.getKey(), "complete".equals(d.status()) ? d.code() : null);
                        }

                        DataTypeConflictHandler conflicts = replace
                                ? DataTypeConflictHandler.REPLACE_HANDLER
                                : new AddTypesOnly(existingPaths);
                        for (DataType candidate : candidates) {
                            DataType resolved = targetDtm.resolve(candidate, conflicts);
                            defined.add(Map.of(
                                    "name", resolved.getName(),
                                    "path", resolved.getPathName(),
                                    "size", resolved.getLength()));
                        }

                        if (!replace) {
                            targetDtm.getAllDataTypes().forEachRemaining(dt -> {
                                if (!existingPaths.contains(dt.getPathName())) {
                                    inverseOps.add(Map.of("op", "remove_type", "path", dt.getPathName()));
                                }
                            });
                            Collections.reverse(inverseOps);
                        }

                        List<String> reanalysisPasses = List.of();
                        List<VersionStore.FunctionDiff> storedDiffs = new ArrayList<>();
                        List<Map<String, Object>> apiDiffs = new ArrayList<>();
                        if (replace && !affectedFuncs.isEmpty()) {
                            ProgramAnalyzer.CommitImpact impact = new ProgramAnalyzer.CommitImpact();
                            for (Function fn : affectedFuncs.values()) {
                                impact.dataOrTypeChangedFuncs.add(fn.getEntryPoint());
                            }
                            ProgramAnalyzer.ReanalysisResult re = ProgramAnalyzer.reanalyzeAfterCommit(p, impact);
                            reanalysisPasses = re.passes();
                            ws.invalidateCache();
                            collectFunctionDiffs(affectedFuncs, beforeCode, storedDiffs, apiDiffs);
                        } else {
                            ws.invalidateCache();
                        }

                        long newVer = persistVersion(actor, "define_type", reason,
                                List.of(Map.of("op", "define_type", "category", categoryPath,
                                        "replace", replace, "c_declaration", cDecl)),
                                inverseOps, storedDiffs);
                        Map<String, Object> out = new LinkedHashMap<>();
                        out.put("ok", true);
                        out.put("version", newVer);
                        out.put("previous_version", current);
                        out.put("replaced", replace);
                        out.put("defined_types", defined);
                        out.put("reanalysis_passes", reanalysisPasses);
                        if (!apiDiffs.isEmpty()) out.put("diffs", apiDiffs);
                        return out;
                    });
                } catch (ApiError err) {
                    throw new ApiError(err.code, err.getMessage(), current);
                } catch (Exception ex) {
                    throw new ApiError("EDIT_FAILED",
                            ex.getMessage() == null ? ex.getClass().getSimpleName() : ex.getMessage(), current);
                }
            }
        });
    }

    Map<String, Object> autoCreateStruct(ApiError.AccessMode mode, String actor, Map<String, Object> args)
            throws Exception {
        requireWrite(mode);
        long expected = ApiError.reqLong(args, "expected_version", store.currentVersion());
        String fnTarget = ApiError.reqStr(args, "function");
        String varName = ApiError.reqStr(args, "var_name");
        String structName = ApiError.optStr(args, "struct_name");
        String catText = ApiError.optStr(args, "category");
        String categoryPath = catText == null ? "/mcp" : (catText.startsWith("/") ? catText : "/" + catText);
        String reason = ApiError.optStr(args, "reason");

        return ws.withWriteLock(() -> {
            long current = store.currentVersion();
            if (expected != current) {
                throw new ApiError("STALE_VERSION",
                        "Version mismatch: expected " + expected + ", current is " + current, current);
            }
            CategoryPath cat;
            try {
                cat = new CategoryPath(categoryPath);
            } catch (IllegalArgumentException ex) {
                throw new ApiError("INVALID_ARGUMENT", "Invalid category '" + categoryPath + "': "
                        + ex.getMessage() + ". Use a path such as /mcp", current);
            }

            try {
                return ws.runEdit(() -> {
                    Program p = ws.program();
                    DataTypeManager dtm = p.getDataTypeManager();
                    Function fn = ws.resolveFunction(fnTarget);
                    String fnAddr = fn.getEntryPoint().toString();

                    if (structName != null) {
                        DataType existing = dtm.getDataType(new DataTypePath(cat, structName));
                        if (existing != null) {
                            throw new ApiError("TYPE_EXISTS",
                                    "Type already exists: " + existing.getPathName(), current);
                        }
                    }

                    Map<String, Function> tracked = new LinkedHashMap<>();
                    tracked.put(fnAddr, fn);
                    int callersAdded = 0;
                    for (Function caller : fn.getCallingFunctions(TaskMonitor.DUMMY)) {
                        if (callersAdded >= ProgramAnalyzer.MAX_REANALYSIS_EXTRA_FUNCS) break;
                        if (tracked.putIfAbsent(caller.getEntryPoint().toString(), caller) == null) {
                            callersAdded++;
                        }
                    }
                    Map<String, String> beforeCode = new LinkedHashMap<>();
                    for (Map.Entry<String, Function> e : tracked.entrySet()) {
                        var d = ws.decompileCached(e.getValue(), DECOMPILE_TIMEOUT_SEC);
                        beforeCode.put(e.getKey(), "complete".equals(d.status()) ? d.code() : null);
                    }

                    Structure resolvedStruct;
                    boolean isParam;
                    FillOutStructureHelper helper = new FillOutStructureHelper(p, TaskMonitor.DUMMY);
                    DecompInterface di = helper.setUpDecompiler(ProgramAnalyzer.buildDecompileOptions(p));
                    if (di == null) {
                        throw new ApiError("EDIT_FAILED", "Could not initialize structure-recovery decompiler", current);
                    }
                    try {
                        DecompileResults dr = di.decompileFunction(fn, DECOMPILE_TIMEOUT_SEC, TaskMonitor.DUMMY);
                        if (dr == null || !dr.decompileCompleted() || dr.getHighFunction() == null) {
                            throw new ApiError("EDIT_FAILED",
                                    "Could not decompile " + fn.getName() + " for auto_create_struct", current);
                        }
                        HighFunction hf = dr.getHighFunction();
                        HighSymbol targetSym = null;
                        if (hf.getLocalSymbolMap() != null) {
                            var symIt = hf.getLocalSymbolMap().getSymbols();
                            while (symIt.hasNext()) {
                                HighSymbol hs = symIt.next();
                                if (!hs.isGlobal() && varName.equals(hs.getName())) {
                                    targetSym = hs;
                                    break;
                                }
                            }
                        }
                        if (targetSym == null) {
                            throw new ApiError("VARIABLE_NOT_FOUND",
                                    "Variable '" + varName + "' not found in " + fn.getName(), current);
                        }
                        isParam = targetSym.isParameter();
                        HighVariable hv = targetSym.getHighVariable();
                        Structure recovered = hv == null ? null
                                : helper.processStructure(hv, fn, false, false, di);
                        if (recovered == null) {
                            throw new ApiError("EDIT_FAILED",
                                    "No structure fields recovered for variable '" + varName + "' in " + fn.getName(),
                                    current);
                        }

                        DataType existingBase = unwrapStructPointer(targetSym.getDataType());
                        if (recovered.getDataTypeManager() == dtm && existingBase == recovered) {
                            resolvedStruct = recovered;
                        } else {
                            if (structName != null) {
                                recovered.setName(structName);
                            }
                            recovered.setCategoryPath(cat);
                            DataType resolvedDt = dtm.resolve(recovered, DataTypeConflictHandler.DEFAULT_HANDLER);
                            if (!(resolvedDt instanceof Structure s)) {
                                throw new ApiError("EDIT_FAILED",
                                        "Resolved auto struct is not a Structure: " + resolvedDt.getPathName(), current);
                            }
                            resolvedStruct = s;
                            PointerDataType ptr = new PointerDataType(resolvedStruct, dtm);
                            HighFunctionDBUtil.updateDBVariable(targetSym, null, ptr, SourceType.USER_DEFINED);
                        }
                    } finally {
                        try {
                            di.closeProgram();
                        } catch (Exception ignored) {
                        }
                        di.dispose();
                    }

                    ProgramAnalyzer.CommitImpact impact = new ProgramAnalyzer.CommitImpact();
                    impact.dataOrTypeChangedFuncs.add(fn.getEntryPoint());
                    if (isParam) {
                        impact.signatureChangedFuncs.add(fn.getEntryPoint());
                    }
                    ProgramAnalyzer.ReanalysisResult re = ProgramAnalyzer.reanalyzeAfterCommit(p, impact);
                    ws.invalidateCache();

                    List<VersionStore.FunctionDiff> storedDiffs = new ArrayList<>();
                    List<Map<String, Object>> apiDiffs = new ArrayList<>();
                    collectFunctionDiffs(Map.of(fnAddr, fn), beforeCode, storedDiffs, apiDiffs);
                    appendPropagatedDiffs(tracked.values(), beforeCode, Set.of(fnAddr), storedDiffs, apiDiffs);

                    long newVer = persistVersion(actor, "auto_create_struct", reason,
                            List.of(Map.of("op", "auto_create_struct", "function", fnAddr,
                                    "var_name", varName, "struct_path", resolvedStruct.getPathName())),
                            List.of(), storedDiffs);

                    Map<String, Object> out = new LinkedHashMap<>();
                    out.put("ok", true);
                    out.put("version", newVer);
                    out.put("previous_version", current);
                    out.put("struct", InspectService.describeType(resolvedStruct));
                    out.put("reanalysis_passes", re.passes());
                    out.put("diffs", apiDiffs);
                    return out;
                });
            } catch (ApiError err) {
                throw err.withVersion(current);
            } catch (Exception ex) {
                throw new ApiError("EDIT_FAILED",
                        ex.getMessage() == null ? ex.getClass().getSimpleName() : ex.getMessage(), current);
            }
        });
    }

    Map<String, Object> revert(ApiError.AccessMode mode, String actor, Map<String, Object> args) throws Exception {
        requireWrite(mode);
        long expected = ApiError.reqLong(args, "expected_version", store.currentVersion());
        long toVersion = ApiError.reqLong(args, "to_version", store.currentVersion());
        String reason = ApiError.optStr(args, "reason");

        return ws.withWriteLock(() -> {
            long current = store.currentVersion();
            if (expected != current) {
                throw new ApiError("STALE_VERSION",
                        "Version mismatch: expected " + expected + ", current is " + current, current);
            }
            if (toVersion < 0 || toVersion >= current) {
                throw new ApiError("INVALID_ARGUMENT",
                        "to_version must be >= 0 and < current version (" + current + ")", current);
            }
            String effectiveReason = reason != null ? reason : "revert to v" + toVersion;
            if (ws.hasSnapshot(toVersion)) {
                return revertViaSnapshot(actor, effectiveReason, toVersion, current);
            }
            List<Map<String, Object>> ops = store.inverseOpsRange(toVersion, current);
            if (ops.isEmpty()) {
                throw new ApiError("REVERT_UNAVAILABLE", "No reversible operations between v" + toVersion + " and v" + current, current);
            }
            Map<String, Object> res = executeBatch("revert", actor, effectiveReason, ops);
            res.put("reverted_to", toVersion);
            res.put("revert_mode", "inverse_ops");
            return res;
        });
    }

    private Map<String, Object> revertViaSnapshot(
            String actor, String reason, long toVersion, long current) throws Exception {
        Set<String> touchedAddrs = store.touchedFunctionAddresses(toVersion, current);
        Program curProg = ws.program();
        Map<String, String> beforeCode = new LinkedHashMap<>();
        Map<String, String> beforeNames = new LinkedHashMap<>();
        for (String addrStr : touchedAddrs) {
            Address a = ws.parseAddress(addrStr);
            Function fn = a == null ? null : curProg.getFunctionManager().getFunctionAt(a);
            if (fn != null) {
                beforeNames.put(addrStr, fn.getName());
                var d = ws.decompileCached(fn, DECOMPILE_TIMEOUT_SEC);
                beforeCode.put(addrStr, "complete".equals(d.status()) ? d.code() : null);
            }
        }

        ProgramWorkspace.RestoreGuard guard = ws.restoreSnapshot(toVersion);
        try {
            Program restoredProg = ws.program();
            List<VersionStore.FunctionDiff> storedDiffs = new ArrayList<>();
            List<Map<String, Object>> apiDiffs = new ArrayList<>();

            for (String addrStr : touchedAddrs) {
                Address a = ws.parseAddress(addrStr);
                Function liveFn = a == null ? null : restoredProg.getFunctionManager().getFunctionAt(a);
                String before = beforeCode.get(addrStr);
                if (liveFn == null) {
                    String delName = beforeNames.getOrDefault(addrStr, "FUN_" + addrStr);
                    String diff = before != null ? ApiError.unifiedDiff(delName + " @ " + addrStr, before, "") : "";
                    storedDiffs.add(new VersionStore.FunctionDiff(addrStr, delName, before, "", diff, "deleted"));
                    Map<String, Object> entry = new LinkedHashMap<>();
                    entry.put("function_address", addrStr);
                    entry.put("function_name", delName);
                    entry.put("decompile_status", "deleted");
                    entry.put("diff", diff);
                    entry.put("variables", List.of());
                    apiDiffs.add(entry);
                    continue;
                }
                ProgramWorkspace.LiveDecompile after = ws.decompileFresh(liveFn, DECOMPILE_TIMEOUT_SEC);
                String afterText = "complete".equals(after.status()) ? after.code() : null;
                String effectiveBefore = before != null ? before : "";
                String diff = afterText != null
                        ? ApiError.unifiedDiff(liveFn.getName() + " @ " + addrStr, effectiveBefore, afterText)
                        : "";
                storedDiffs.add(new VersionStore.FunctionDiff(
                        addrStr, liveFn.getName(), before, afterText, diff, after.status()));
                Map<String, Object> entry = new LinkedHashMap<>();
                entry.put("function_address", addrStr);
                entry.put("function_name", liveFn.getName());
                entry.put("decompile_status", after.status());
                if (after.error() != null) entry.put("decompile_error", after.error());
                entry.put("diff", diff);
                entry.put("variables", ws.extractVariables(liveFn, after.highFunction()));
                apiDiffs.add(entry);
            }

            List<Map<String, Object>> ops = List.of(Map.of(
                    "op", "snapshot_revert",
                    "to_version", toVersion,
                    "from_version", current));
            List<Map<String, Object>> inv = List.of(Map.of(
                    "op", "snapshot_revert",
                    "to_version", current));
            long newVer = persistVersion(actor, "revert", reason, ops, inv, storedDiffs);
            guard.commitCleanup();

            Map<String, Object> out = new LinkedHashMap<>();
            out.put("ok", true);
            out.put("version", newVer);
            out.put("previous_version", current);
            out.put("reverted_to", toVersion);
            out.put("revert_mode", "snapshot");
            out.put("diffs", apiDiffs);
            return out;
        } catch (Throwable failure) {
            if (ws.isSavingVersion()) {
                ws.markRecoveryRequired();
            } else {
                guard.rollbackRestore();
            }
            if (ws.recoveryRequired() && failure instanceof Exception) {
                ApiError err = new ApiError("RECOVERY_REQUIRED", "Restart the server to recover the workspace", current);
                err.initCause(failure);
                throw err;
            }
            if (failure instanceof ApiError err) throw err.withVersion(current);
            throw new ApiError("EDIT_FAILED",
                    failure.getMessage() == null ? failure.getClass().getSimpleName() : failure.getMessage(),
                    current);
        }
    }

    Map<String, Object> saveCheckpoint(ApiError.AccessMode mode, String actor, Map<String, Object> args) throws Exception {
        requireWrite(mode);
        String label = ApiError.optStr(args, "label");
        return ws.withWriteLock(() -> {
            long ver = store.currentVersion();
            store.tagCheckpoint(ver, label);
            Map<String, Object> out = new LinkedHashMap<>();
            out.put("ok", true);
            out.put("version", ver);
            out.put("saved", true);
            out.put("label", label == null ? "checkpoint-v" + ver : label);
            return out;
        });
    }

    private Map<String, Object> executeBatch(
            String operation,
            String actor,
            String reason,
            List<Map<String, Object>> ops) throws Exception {
        long current = store.currentVersion();
        editIndex = -1;
        try {
            return ws.runEdit(() -> applyAndRecordBatch(operation, actor, reason, ops, current));
        } catch (Exception ex) {
            ApiError err = ex instanceof ApiError api
                    ? api.withVersion(current)
                    : new ApiError("EDIT_FAILED",
                            ex.getMessage() == null ? ex.getClass().getSimpleName() : ex.getMessage(), current);
            if ("apply_edits".equals(operation) && editIndex >= 0) {
                throw err.atEdit(editIndex, ops.get(editIndex).get("op"));
            }
            throw err;
        }
    }

    private Map<String, Object> applyAndRecordBatch(
            String operation, String actor, String reason, List<Map<String, Object>> ops, long current)
            throws Exception {
        Program p = ws.program();
        PreResolution pre = preResolveTouchedFunctions(ops);
        Map<String, String> beforeCode = new LinkedHashMap<>();
        Map<String, String> beforeNames = new HashMap<>();
        for (Map.Entry<String, Function> e : pre.touchedFunctions.entrySet()) {
            beforeNames.put(e.getKey(), e.getValue().getName());
            var d = ws.decompileCached(e.getValue(), DECOMPILE_TIMEOUT_SEC);
            beforeCode.put(e.getKey(), "complete".equals(d.status()) ? d.code() : null);
        }
        if ("apply_edits".equals(operation)) {
            for (Address candAddr : pre.propagationCandidateAddrs) {
                Function cf = p.getFunctionManager().getFunctionAt(candAddr);
                if (cf == null) continue;
                String key = cf.getEntryPoint().toString();
                if (!beforeCode.containsKey(key)) {
                    var d = ws.decompileCached(cf, DECOMPILE_TIMEOUT_SEC);
                    beforeCode.put(key, "complete".equals(d.status()) ? d.code() : null);
                }
            }
        }

        // Revert ops name variables as they are at that step, so only apply_edits needs the snapshot.
        BatchVars vars = new BatchVars();
        vars.checkNames = "apply_edits".equals(operation);
        if (vars.checkNames) snapshotVariables(ops, pre, vars);
        ProgramAnalyzer.CommitImpact impact = "apply_edits".equals(operation)
                ? new ProgramAnalyzer.CommitImpact() : null;
        List<List<Map<String, Object>>> perOpInverses = new ArrayList<>();
        for (editIndex = 0; editIndex < ops.size(); editIndex++) {
            List<Map<String, Object>> inv = applyOp(ops.get(editIndex), vars, impact);
            if (inv != null && !inv.isEmpty()) perOpInverses.add(inv);
            if ("revert".equals(operation)) vars.renamed.clear();
            ws.invalidateCache();
        }
        editIndex = -1;

        for (String createdAddrStr : pre.pendingCreatedAddrs) {
            Address createdAddr = ws.parseAddress(createdAddrStr);
            if (createdAddr != null) {
                Function createdFn = p.getFunctionManager().getFunctionAt(createdAddr);
                if (createdFn != null) pre.touchedFunctions.putIfAbsent(createdAddrStr, createdFn);
            }
        }

        List<String> reanalysisPasses = List.of();
        Set<Function> extraImpacted = Set.of();
        if (impact != null && !impact.isEmpty()) {
            ProgramAnalyzer.ReanalysisResult re = ProgramAnalyzer.reanalyzeAfterCommit(p, impact);
            reanalysisPasses = re.passes();
            extraImpacted = re.impactedFunctions();
            ws.invalidateCache();
        }

        List<VersionStore.FunctionDiff> storedDiffs = new ArrayList<>();
        List<Map<String, Object>> apiDiffs = new ArrayList<>();
        collectBatchFunctionDiffs(
                p, pre.touchedFunctions, beforeCode, pre.pendingCreatedAddrs, beforeNames, storedDiffs, apiDiffs);
        appendPropagatedDiffs(extraImpacted, beforeCode, pre.touchedFunctions.keySet(), storedDiffs, apiDiffs);

        List<Map<String, Object>> inverseOps = new ArrayList<>();
        Collections.reverse(perOpInverses);
        for (List<Map<String, Object>> group : perOpInverses) {
            inverseOps.addAll(group);
        }
        long newVersion = persistVersion(actor, operation, reason, ops, inverseOps, storedDiffs);

        Map<String, Object> out = new LinkedHashMap<>();
        out.put("ok", true);
        out.put("version", newVersion);
        out.put("previous_version", current);
        if ("apply_edits".equals(operation)) {
            out.put("reanalysis_passes", reanalysisPasses);
        }
        out.put("diffs", apiDiffs);
        return out;
    }

    private void collectFunctionDiffs(
            Map<String, Function> funcs,
            Map<String, String> beforeCode,
            List<VersionStore.FunctionDiff> storedDiffs,
            List<Map<String, Object>> apiDiffs) throws Exception {
        collectBatchFunctionDiffs(ws.program(), funcs, beforeCode, Set.of(), Map.of(), storedDiffs, apiDiffs);
    }

    private void collectBatchFunctionDiffs(
            Program p,
            Map<String, Function> funcs,
            Map<String, String> beforeCode,
            Set<String> createdAddrs,
            Map<String, String> beforeNames,
            List<VersionStore.FunctionDiff> storedDiffs,
            List<Map<String, Object>> apiDiffs) throws Exception {
        for (Map.Entry<String, Function> e : funcs.entrySet()) {
            String addr = e.getKey();
            Address entryAddr = ws.parseAddress(addr);
            Function liveFn = entryAddr == null ? null : p.getFunctionManager().getFunctionAt(entryAddr);
            String before = beforeCode.get(addr);

            if (liveFn == null) {
                String delName = beforeNames.getOrDefault(addr, e.getValue().getName());
                String diff = before != null ? ApiError.unifiedDiff(delName + " @ " + addr, before, "") : "";
                storedDiffs.add(new VersionStore.FunctionDiff(addr, delName, before, "", diff, "deleted"));

                Map<String, Object> entry = new LinkedHashMap<>();
                entry.put("function_address", addr);
                entry.put("function_name", delName);
                entry.put("decompile_status", "deleted");
                entry.put("diff", diff);
                entry.put("variables", List.of());
                apiDiffs.add(entry);
                continue;
            }

            ProgramWorkspace.LiveDecompile after = ws.decompileFresh(liveFn, DECOMPILE_TIMEOUT_SEC);
            String afterText = "complete".equals(after.status()) ? after.code() : null;
            String effectiveBefore = before != null ? before : (createdAddrs.contains(addr) ? "" : null);
            String diff = (effectiveBefore != null && afterText != null)
                    ? ApiError.unifiedDiff(liveFn.getName() + " @ " + addr, effectiveBefore, afterText)
                    : "";
            storedDiffs.add(new VersionStore.FunctionDiff(addr, liveFn.getName(), effectiveBefore, afterText, diff, after.status()));

            Map<String, Object> entry = new LinkedHashMap<>();
            entry.put("function_address", addr);
            entry.put("function_name", liveFn.getName());
            entry.put("decompile_status", after.status());
            if (after.error() != null) entry.put("decompile_error", after.error());
            entry.put("diff", diff);
            entry.put("variables", ws.extractVariables(liveFn, after.highFunction()));
            apiDiffs.add(entry);
        }
    }

    private void appendPropagatedDiffs(
            Collection<Function> candidates,
            Map<String, String> beforeCode,
            Set<String> alreadyEmitted,
            List<VersionStore.FunctionDiff> storedDiffs,
            List<Map<String, Object>> apiDiffs) throws Exception {
        if (candidates == null || candidates.isEmpty()) return;
        Set<String> seen = new LinkedHashSet<>(alreadyEmitted);
        for (Function fn : candidates) {
            if (fn == null || fn.isDeleted()) continue;
            String addr = fn.getEntryPoint().toString();
            if (!seen.add(addr)) continue;
            ProgramWorkspace.LiveDecompile after = ws.decompileFresh(fn, DECOMPILE_TIMEOUT_SEC);
            String afterText = "complete".equals(after.status()) ? after.code() : null;
            String before = beforeCode.get(addr);
            if (before != null && Objects.equals(before, afterText)) continue;
            String diff = (before != null && afterText != null)
                    ? ApiError.unifiedDiff(fn.getName() + " @ " + addr, before, afterText)
                    : "";
            storedDiffs.add(new VersionStore.FunctionDiff(addr, fn.getName(), before, afterText, diff, after.status()));
            Map<String, Object> entry = new LinkedHashMap<>();
            entry.put("function_address", addr);
            entry.put("function_name", fn.getName());
            entry.put("decompile_status", after.status());
            if (after.error() != null) entry.put("decompile_error", after.error());
            entry.put("propagated", true);
            entry.put("diff", diff);
            entry.put("variables", ws.extractVariables(fn, after.highFunction()));
            apiDiffs.add(entry);
        }
    }

    private long persistVersion(String actor, String operation, String reason, List<Map<String, Object>> ops,
                                List<Map<String, Object>> inverseOps, List<VersionStore.FunctionDiff> diffs)
            throws Exception {
        ws.checkEditTransaction();
        long version = store.recordVersion(actor, operation, reason, ops, inverseOps, diffs, ws::saveVersion);
        ws.versionPublished();
        return version;
    }

    private PreResolution preResolveTouchedFunctions(List<Map<String, Object>> ops) {
        Program p = ws.program();
        PreResolution pre = new PreResolution();
        for (editIndex = 0; editIndex < ops.size(); editIndex++) {
            Map<String, Object> op = ops.get(editIndex);
            String kind = ApiError.reqStr(op, "op");
            switch (kind) {
                case "create_function" -> {
                    Address addr = ws.parseAddress(ApiError.reqStr(op, "target"));
                    if (addr == null) throw new ApiError("INVALID_ARGUMENT", "Invalid address for create_function", null);
                    String addrKey = addr.toString();
                    pre.pendingCreatedAddrs.add(addrKey);
                    String name = ApiError.optStr(op, "name");
                    if (name != null) pre.pendingCreatedNames.put(name.toLowerCase(Locale.ROOT), addrKey);
                }
                case "rename_function" -> {
                    String target = ApiError.reqStr(op, "target");
                    String newName = ApiError.reqStr(op, "new_name");
                    Function fn = resolvePreFunction(target, pre);
                    if (fn != null) {
                        pre.touchedFunctions.putIfAbsent(fn.getEntryPoint().toString(), fn);
                        pre.fnAliases.put(newName.toLowerCase(Locale.ROOT), fn);
                    } else {
                        String pending = pendingCreatedAddr(target, pre);
                        if (pending != null) pre.pendingCreatedNames.put(newName.toLowerCase(Locale.ROOT), pending);
                    }
                }
                case "set_signature" -> {
                    String target = ApiError.reqStr(op, "target");
                    String sig = ApiError.reqStr(op, "signature");
                    Function fn = resolvePreFunction(target, pre);
                    if (fn != null) {
                        pre.touchedFunctions.putIfAbsent(fn.getEntryPoint().toString(), fn);
                        recordCallersForPropagation(fn, pre);
                    }
                    String sigName = extractSignatureName(sig);
                    if (sigName != null) {
                        if (fn != null) pre.fnAliases.put(sigName.toLowerCase(Locale.ROOT), fn);
                        else {
                            String pending = pendingCreatedAddr(target, pre);
                            if (pending != null) pre.pendingCreatedNames.put(sigName.toLowerCase(Locale.ROOT), pending);
                        }
                    }
                }
                case "set_custom_signature" -> {
                    Function fn = resolvePreFunction(ApiError.reqStr(op, "target"), pre);
                    if (fn != null) {
                        pre.touchedFunctions.putIfAbsent(fn.getEntryPoint().toString(), fn);
                        recordCallersForPropagation(fn, pre);
                        String newName = ApiError.optStr(op, "name");
                        if (newName != null) pre.fnAliases.put(newName.toLowerCase(Locale.ROOT), fn);
                    }
                }
                case "override_callsite" -> {
                    String fnHint = ApiError.optStr(op, "function");
                    Function fn = null;
                    if (fnHint != null) {
                        fn = resolvePreFunction(fnHint, pre);
                    } else {
                        Address cs = ws.parseAddress(ApiError.reqStr(op, "callsite"));
                        if (cs != null) fn = p.getFunctionManager().getFunctionContaining(cs);
                    }
                    if (fn != null) {
                        pre.touchedFunctions.putIfAbsent(fn.getEntryPoint().toString(), fn);
                        recordCallersForPropagation(fn, pre);
                    }
                }
                case "set_function_flags" -> {
                    Function fn = resolvePreFunction(ApiError.reqStr(op, "target"), pre);
                    if (fn != null) {
                        pre.touchedFunctions.putIfAbsent(fn.getEntryPoint().toString(), fn);
                        recordCallersForPropagation(fn, pre);
                    }
                }
                case "manage_xref" -> {
                    Address from = ws.parseAddress(ApiError.reqStr(op, "from"));
                    Address to = ws.parseAddress(ApiError.reqStr(op, "to"));
                    Function fromFn = from == null ? null : p.getFunctionManager().getFunctionContaining(from);
                    if (fromFn != null) pre.touchedFunctions.putIfAbsent(fromFn.getEntryPoint().toString(), fromFn);
                    Function toFn = to == null ? null : p.getFunctionManager().getFunctionContaining(to);
                    if (toFn != null) pre.touchedFunctions.putIfAbsent(toFn.getEntryPoint().toString(), toFn);
                }
                case "set_flow_override" -> {
                    Address a = ws.parseAddress(ApiError.reqStr(op, "address"));
                    Function fn = a == null ? null : p.getFunctionManager().getFunctionContaining(a);
                    if (fn != null) pre.touchedFunctions.putIfAbsent(fn.getEntryPoint().toString(), fn);
                }
                case "set_equate" -> {
                    Address addr = ws.parseAddress(ApiError.reqStr(op, "address"));
                    Function fn = addr == null ? null : p.getFunctionManager().getFunctionContaining(addr);
                    if (fn != null) pre.touchedFunctions.putIfAbsent(fn.getEntryPoint().toString(), fn);
                }
                case "set_union_field" -> {
                    Function fn = resolvePreFunction(ApiError.reqStr(op, "function"), pre);
                    if (fn != null) pre.touchedFunctions.putIfAbsent(fn.getEntryPoint().toString(), fn);
                }
                case "fix_code_unit" -> {
                    String action = ApiError.reqStr(op, "action");
                    String target = ApiError.reqStr(op, "target");
                    if ("set_function_body".equals(action)) {
                        Function fn = resolvePreFunction(target, pre);
                        if (fn != null) {
                            pre.touchedFunctions.putIfAbsent(fn.getEntryPoint().toString(), fn);
                            recordCallersForPropagation(fn, pre);
                        }
                    } else if ("create_array".equals(action)) {
                        Address addr = ws.parseAddress(target);
                        String fnHint = ApiError.optStr(op, "function");
                        if (fnHint != null) {
                            Function fn = resolvePreFunction(fnHint, pre);
                            if (fn != null) pre.touchedFunctions.putIfAbsent(fn.getEntryPoint().toString(), fn);
                        } else if (addr != null) {
                            addReferencingFunctions(p, addr, addr, pre.touchedFunctions, MAX_AUTO_GLOBAL_REFS);
                        }
                    } else {
                        Address addr = ws.parseAddress(target);
                        Function fn = addr == null ? null : p.getFunctionManager().getFunctionContaining(addr);
                        if (fn != null) pre.touchedFunctions.putIfAbsent(fn.getEntryPoint().toString(), fn);
                    }
                }
                case "rename_var", "set_var_type", "reset_var" -> {
                    Function fn = resolvePreFunction(ApiError.reqStr(op, "function"), pre);
                    if (fn != null) pre.touchedFunctions.putIfAbsent(fn.getEntryPoint().toString(), fn);
                }
                case "delete_function", "reset_signature" -> {
                    Function fn = resolvePreFunction(ApiError.reqStr(op, "target"), pre);
                    if (fn != null) pre.touchedFunctions.putIfAbsent(fn.getEntryPoint().toString(), fn);
                }
                case "set_comment" -> {
                    String ctype = ApiError.optStr(op, "comment_type");
                    String target = ApiError.reqStr(op, "target");
                    if ("var".equals(ctype) || "function".equals(ctype) || "plate".equals(ctype) || ctype == null) {
                        Function fn = resolvePreFunction(target, pre);
                        if (fn != null) pre.touchedFunctions.putIfAbsent(fn.getEntryPoint().toString(), fn);
                    } else {
                        Address a = ws.parseAddress(target);
                        Function fn = a == null ? null : p.getFunctionManager().getFunctionContaining(a);
                        if (fn != null) pre.touchedFunctions.putIfAbsent(fn.getEntryPoint().toString(), fn);
                    }
                }
                case "rename_global", "set_global_type", "reset_global_name" -> {
                    String target = ApiError.reqStr(op, "target");
                    Address gAddr = resolveGlobalAddrForPre(target, pre);
                    if ("rename_global".equals(kind) && gAddr != null) {
                        String newName = ApiError.reqStr(op, "new_name");
                        pre.globalAliases.put(newName.toLowerCase(Locale.ROOT), gAddr);
                    }
                    String fnHint = ApiError.optStr(op, "function");
                    if (fnHint != null) {
                        Function fn = resolvePreFunction(fnHint, pre);
                        if (fn != null) pre.touchedFunctions.putIfAbsent(fn.getEntryPoint().toString(), fn);
                    } else if (gAddr != null) {
                        Address scanEnd = computeGlobalScanEnd(p, gAddr, kind, op);
                        addReferencingFunctions(p, gAddr, scanEnd, pre.touchedFunctions, MAX_AUTO_GLOBAL_REFS);
                    }
                }
                case "remove_type", "clear_data" -> {
                    String fnHint = ApiError.optStr(op, "function");
                    if (fnHint != null) {
                        Function fn = resolvePreFunction(fnHint, pre);
                        if (fn != null) pre.touchedFunctions.putIfAbsent(fn.getEntryPoint().toString(), fn);
                    }
                }
                default -> throw new ApiError("INVALID_ARGUMENT", "Unsupported edit op: " + kind, null);
            }
        }
        editIndex = -1;
        return pre;
    }

    private Function resolvePreFunction(String target, PreResolution pre) {
        Program p = ws.program();
        Address addr = ws.parseAddress(target);
        if (addr != null) {
            if (pre.pendingCreatedAddrs.contains(addr.toString())) return null;
            Function exact = p.getFunctionManager().getFunctionAt(addr);
            if (exact != null) return exact;
            Function containing = p.getFunctionManager().getFunctionContaining(addr);
            if (containing != null) return containing;
            return ws.resolveFunction(target);
        }
        String key = target.trim().toLowerCase(Locale.ROOT);
        if (pre.fnAliases.containsKey(key)) return pre.fnAliases.get(key);
        if (pre.pendingCreatedNames.containsKey(key)) return null;
        return ws.resolveFunction(target);
    }

    private String pendingCreatedAddr(String target, PreResolution pre) {
        Address addr = ws.parseAddress(target);
        if (addr != null && pre.pendingCreatedAddrs.contains(addr.toString())) {
            return addr.toString();
        }
        return pre.pendingCreatedNames.get(target.trim().toLowerCase(Locale.ROOT));
    }

    private static String extractSignatureName(String sig) {
        int paren = sig.indexOf('(');
        if (paren <= 0) return null;
        String head = sig.substring(0, paren).stripTrailing();
        Matcher m = SIG_NAME_PATTERN.matcher(head);
        if (!m.matches() || m.group(1).isBlank()) return null;
        return m.group(2);
    }

    private Address resolveGlobalAddrForPre(String target, PreResolution pre) {
        Address addr = ws.parseAddress(target);
        if (addr != null) return addr;
        Address aliased = pre.globalAliases.get(target.trim().toLowerCase(Locale.ROOT));
        if (aliased != null) return aliased;
        List<Symbol> found = ws.program().getSymbolTable().getGlobalSymbols(target.trim());
        return found.size() == 1 ? found.getFirst().getAddress() : null;
    }

    private Address computeGlobalScanEnd(Program p, Address start, String kind, Map<String, Object> op) {
        Address scanEnd = start;
        Data existing = p.getListing().getDefinedDataAt(start);
        if (existing != null && existing.getMaxAddress().compareTo(scanEnd) > 0) {
            scanEnd = existing.getMaxAddress();
        }
        if ("set_global_type".equals(kind)) {
            String typeSpec = ApiError.optStr(op, "type");
            if (typeSpec != null) {
                try {
                    DataType dt = parseType(typeSpec);
                    if (dt.getLength() > 0) {
                        Address end = start.addNoWrap(dt.getLength() - 1L);
                        if (end.compareTo(scanEnd) > 0) scanEnd = end;
                    }
                } catch (Exception ignored) {
                }
            }
        }
        return scanEnd;
    }

    private static void addReferencingFunctions(
            Program p,
            Address start,
            Address end,
            Map<String, Function> touchedFunctions,
            int maxFuncs) {
        var refMgr = p.getReferenceManager();
        var destIt = refMgr.getReferenceDestinationIterator(new AddressSet(start, end), true);
        int added = 0;
        while (destIt.hasNext() && added < maxFuncs) {
            Address dest = destIt.next();
            ReferenceIterator refs = refMgr.getReferencesTo(dest);
            while (refs.hasNext() && added < maxFuncs) {
                Reference ref = refs.next();
                Function refFn = p.getFunctionManager().getFunctionContaining(ref.getFromAddress());
                if (refFn != null && touchedFunctions.putIfAbsent(refFn.getEntryPoint().toString(), refFn) == null) {
                    added++;
                }
            }
        }
    }

    private static void recordCallersForPropagation(Function fn, PreResolution pre) {
        int added = 0;
        for (Function caller : fn.getCallingFunctions(TaskMonitor.DUMMY)) {
            if (added >= ProgramAnalyzer.MAX_REANALYSIS_EXTRA_FUNCS) break;
            if (pre.propagationCandidateAddrs.add(caller.getEntryPoint())) added++;
        }
    }

    private List<Map<String, Object>> applyOp(
            Map<String, Object> op, BatchVars vars, ProgramAnalyzer.CommitImpact impact) throws Exception {
        String kind = ApiError.reqStr(op, "op");
        Program p = ws.program();

        return switch (kind) {
            case "rename_function" -> {
                Function fn = ws.resolveFunction(ApiError.reqStr(op, "target"));
                String oldName = fn.getName();
                String newName = ApiError.reqStr(op, "new_name");
                fn.setName(newName, SourceType.USER_DEFINED);
                yield List.of(Map.of("op", "rename_function", "target", fn.getEntryPoint().toString(), "new_name", oldName));
            }
            case "rename_var" -> {
                Function fn = ws.resolveFunction(ApiError.reqStr(op, "function"));
                String fnAddr = fn.getEntryPoint().toString();
                String requestedName = ApiError.reqStr(op, "var_name");
                String newName = ApiError.reqStr(op, "new_name");
                VarHandle vh = resolveVar(fn, requestedName, vars);
                String oldName = vh.name();
                boolean unstored = vh.unstored();
                if (vars.checkNames && !newName.equals(oldName) && variableNames(fn).contains(newName)) {
                    // Ghidra would accept this and silently rename the other variable to a temporary name.
                    throw new ApiError("NAME_TAKEN", fn.getName() + " already has a variable named '" + newName
                            + "'. Choose another name, or rename that variable first", null);
                }
                vh.rename(newName);
                var aliases = vars.renamed.computeIfAbsent(fnAddr, k -> new HashMap<>());
                aliases.replaceAll((alias, name) -> name.equals(oldName) ? newName : name);
                aliases.put(requestedName, newName);
                aliases.put(newName, newName);
                yield List.of(unstored
                        ? resetVarOp(fnAddr, newName, oldName)
                        : Map.of("op", "rename_var", "function", fnAddr, "var_name", newName, "new_name", oldName));
            }
            case "set_var_type" -> {
                Function fn = ws.resolveFunction(ApiError.reqStr(op, "function"));
                String fnAddr = fn.getEntryPoint().toString();
                String requestedName = ApiError.reqStr(op, "var_name");
                DataType dt = parseType(ApiError.reqStr(op, "type"));
                VarHandle vh = resolveVar(fn, requestedName, vars);
                String oldPath = vh.dataTypePath();
                boolean unstored = vh.unstored();
                if (ApiError.optBool(op, "allow_resize", false)) removeOverlappedLocals(fn, vh, dt.getLength());
                try {
                    vh.setType(dt);
                } catch (Exception ex) {
                    if (ex.getMessage() == null || !ex.getMessage().contains("storage conflict")) throw ex;
                    throw new ApiError("EDIT_FAILED", ex.getMessage()
                            + " Pass allow_resize=true to replace the stack locals it covers", null);
                }
                yield List.of(unstored
                        ? resetVarOp(fnAddr, vh.name(), vh.name())
                        : Map.of("op", "set_var_type", "function", fnAddr, "var_name", vh.name(), "type", oldPath));
            }
            case "reset_var" -> removeStoredVariable(op);
            case "rename_global" -> List.of(renameGlobalOp(op));
            case "reset_global_name" -> List.of(resetGlobalNameOp(op));
            case "set_global_type" -> setGlobalTypeOp(op, impact);
            case "clear_data" -> clearDataOp(op);
            case "set_signature" -> List.of(setSignatureOp(op, vars, impact));
            case "reset_signature" -> List.of(resetSignatureOp(op));
            case "create_function" -> createFunctionOp(op, impact);
            case "delete_function" -> deleteFunctionOp(op);
            case "set_comment" -> List.of(applyComment(op, vars));
            case "override_callsite" -> overrideCallsiteOp(op, impact);
            case "set_function_flags" -> setFunctionFlagsOp(op, impact);
            case "manage_xref" -> manageXrefOp(op, impact);
            case "set_flow_override" -> List.of(setFlowOverrideOp(op, impact));
            case "set_equate" -> setEquateOp(op);
            case "set_custom_signature" -> setCustomSignatureOp(op, vars, impact);
            case "set_union_field" -> setUnionFieldOp(op, impact);
            case "fix_code_unit" -> fixCodeUnitOp(op, impact);
            case "remove_type" -> {
                String path = ApiError.reqStr(op, "path");
                DataType dt = p.getDataTypeManager().getDataType(path);
                if (dt != null && !p.getDataTypeManager().remove(dt)) {
                    throw new ApiError("EDIT_FAILED", "Could not remove type " + path, null);
                }
                yield List.of();
            }
            default -> throw new ApiError("INVALID_ARGUMENT", "Unsupported edit op: " + kind, null);
        };
    }

    /** Removes the other stored stack locals inside the bytes a retyped stack variable will take. */
    private static void removeOverlappedLocals(Function fn, VarHandle target, int length) {
        Integer start = target.stackOffset();
        if (start == null || length <= 0) return;
        for (Variable v : fn.getLocalVariables()) {
            if (!v.isStackVariable() || v.getName().equals(target.name())) continue;
            int offset = v.getStackOffset();
            if (offset < start + length && offset + v.getLength() > start) fn.removeVariable(v);
        }
    }

    /** Inverse of the edit that first stored a decompiler local: forget it, so its automatic name returns. */
    private static Map<String, Object> resetVarOp(String fnAddr, String name, String automaticName) {
        return Map.of("op", "reset_var", "function", fnAddr, "var_name", name, "automatic_name", automaticName);
    }

    /** Applies reset_var and returns the ops that store the variable again. */
    private List<Map<String, Object>> removeStoredVariable(Map<String, Object> op) throws Exception {
        Function fn = ws.resolveFunction(ApiError.reqStr(op, "function"));
        String name = ApiError.reqStr(op, "var_name");
        String automaticName = ApiError.reqStr(op, "automatic_name");
        Variable stored = null;
        for (Variable v : fn.getAllVariables()) {
            if (v.getName().equals(name)) stored = v;
        }
        if (stored == null) {
            throw new ApiError("VARIABLE_NOT_FOUND", "Variable '" + name + "' not found in " + fn.getName(), null);
        }
        String type = stored.getDataType().getPathName();
        String comment = stored.getComment();
        fn.removeVariable(stored);

        String fnAddr = fn.getEntryPoint().toString();
        List<Map<String, Object>> redo = new ArrayList<>();
        if (!automaticName.equals(name)) {
            redo.add(Map.of("op", "rename_var", "function", fnAddr, "var_name", automaticName, "new_name", name));
        }
        redo.add(Map.of("op", "set_var_type", "function", fnAddr, "var_name", name, "type", type));
        if (comment != null) {
            redo.add(Map.of("op", "set_comment", "comment_type", "var", "target", fnAddr,
                    "var_name", name, "text", comment));
        }
        return redo;
    }

    private Map<String, Object> renameGlobalOp(Map<String, Object> op) throws Exception {
        GlobalHandle gh = resolveGlobal(ApiError.reqStr(op, "target"));
        String oldName = gh.symbol.getName();
        // Writing an automatic name such as DAT_00404018 back would pin it, even after the data type changes.
        boolean automatic = gh.symbol.isDynamic();
        String newName = ApiError.reqStr(op, "new_name");
        gh.symbol.setName(newName, SourceType.USER_DEFINED);
        Map<String, Object> inv = new LinkedHashMap<>();
        inv.put("op", automatic ? "reset_global_name" : "rename_global");
        inv.put("target", gh.address.toString());
        if (!automatic) inv.put("new_name", oldName);
        String fnHint = ApiError.optStr(op, "function");
        if (fnHint != null) inv.put("function", fnHint);
        return inv;
    }

    /** Removes a global's stored name and returns the op that stores it again. */
    private Map<String, Object> resetGlobalNameOp(Map<String, Object> op) {
        GlobalHandle gh = resolveGlobal(ApiError.reqStr(op, "target"));
        Map<String, Object> redo = new LinkedHashMap<>();
        redo.put("op", "rename_global");
        redo.put("target", gh.address.toString());
        redo.put("new_name", gh.symbol.getName());
        String fnHint = ApiError.optStr(op, "function");
        if (fnHint != null) redo.put("function", fnHint);
        if (!gh.symbol.delete()) {
            throw new ApiError("REVERT_UNAVAILABLE", "Cannot remove the name of global " + gh.address, null);
        }
        return redo;
    }

    private List<Map<String, Object>> setGlobalTypeOp(
            Map<String, Object> op, ProgramAnalyzer.CommitImpact impact) throws Exception {
        Program p = ws.program();
        String target = ApiError.reqStr(op, "target");
        Address addr = null;
        if (ProgramWorkspace.hasExplicitAddressPrefix(target)) {
            addr = ws.parseAddress(target);
        } else {
            List<Symbol> found = p.getSymbolTable().getGlobalSymbols(target.trim());
            if (found.size() == 1) addr = found.getFirst().getAddress();
            else if (found.size() > 1) {
                throw new ApiError("AMBIGUOUS_TARGET", "Multiple globals named " + target + "; pass address", null);
            } else {
                addr = ws.parseAddress(target);
            }
        }
        if (addr == null) addr = resolveGlobal(target).address;

        Boolean isVolatile = op.get("volatile") == null ? null : ApiError.optBool(op, "volatile", false);
        if (isVolatile != null && op.get("type") == null) return setGlobalVolatile(op, addr, isVolatile, impact);

        DataType newType = parseType(ApiError.reqStr(op, "type"));
        int explicitLen = op.get("length") == null ? 0 : ApiError.optInt(op, "length", 0, 1, 1_048_576);
        int newLen = newType.getLength() > 0 ? newType.getLength() : explicitLen;
        if (newLen <= 0) {
            throw new ApiError("UNSAFE_GLOBAL_TYPE", "Global data type must have fixed positive size", null);
        }

        Address end;
        try {
            end = addr.addNoWrap(newLen - 1L);
        } catch (AddressOverflowException ex) {
            throw new ApiError("UNSAFE_GLOBAL_TYPE", "Type extends past end of address space", null);
        }

        MemoryBlock block = p.getMemory().getBlock(addr);
        if (block == null || !block.contains(end) || block.isExecute()) {
            throw new ApiError("UNSAFE_GLOBAL_TYPE",
                    "Target range [" + addr + ".." + end + "] is not within non-executable memory", null);
        }
        if (p.getListing().getInstructions(new AddressSet(addr, end), true).hasNext()) {
            throw new ApiError("UNSAFE_GLOBAL_TYPE",
                    "Target range [" + addr + ".." + end + "] contains decoded instructions", null);
        }

        Data containing = p.getListing().getDefinedDataContaining(addr);
        if (containing != null && !containing.getAddress().equals(addr)) {
            throw new ApiError("UNSAFE_GLOBAL_TYPE",
                    "Address " + addr + " is inside existing data unit at " + containing.getAddress()
                            + "; target the base address instead", null);
        }

        Data existingAtStart = p.getListing().getDefinedDataAt(addr);
        boolean allowResize = ApiError.optBool(op, "allow_resize", false);
        if (!allowResize) {
            if (existingAtStart != null && newLen > existingAtStart.getLength()) {
                throw new ApiError("UNSAFE_GLOBAL_TYPE",
                        "Type size " + newLen + " exceeds existing data size " + existingAtStart.getLength()
                                + " at " + addr + "; pass allow_resize=true to replace overlapping data units", null);
            }
            if (existingAtStart == null && p.getListing().getDefinedData(new AddressSet(addr, end), true).hasNext()) {
                throw new ApiError("UNSAFE_GLOBAL_TYPE",
                        "Type overlaps existing defined data; pass allow_resize=true to replace", null);
            }
        }

        Address clearEnd = end;
        if (existingAtStart != null && existingAtStart.getMaxAddress().compareTo(clearEnd) > 0) {
            clearEnd = existingAtStart.getMaxAddress();
        }
        Data tail = p.getListing().getDefinedDataContaining(clearEnd);
        if (tail != null && tail.getMaxAddress().compareTo(clearEnd) > 0) {
            clearEnd = tail.getMaxAddress();
        }

        List<CapturedData> priorUnits = captureDataUnitsInRange(p, addr, clearEnd);
        Map<CommentType, String> preservedStartComments = existingAtStart != null ? captureComments(existingAtStart) : Map.of();

        p.getListing().clearCodeUnits(addr, clearEnd, false);
        Data newData = newType.getLength() > 0
                ? p.getListing().createData(addr, newType)
                : p.getListing().createData(addr, newType, newLen);
        applyCommentsToData(newData, preservedStartComments, op.get("comments"));
        // A retype keeps the volatile mark of the unit it replaces unless the edit says otherwise.
        boolean wasVolatile = priorUnits.stream()
                .anyMatch(cd -> cd.isVolatile() && cd.address().equals(newData.getAddress().toString()));
        if (isVolatile != null ? isVolatile : wasVolatile) setMutability(newData, true);

        String fnHint = ApiError.optStr(op, "function");
        recordDataChange(addr, clearEnd, fnHint, impact);
        long clearLen = clearEnd.subtract(addr) + 1L;
        List<Map<String, Object>> inv = new ArrayList<>();
        Map<String, Object> clearInv = new LinkedHashMap<>();
        clearInv.put("op", "clear_data");
        clearInv.put("target", addr.toString());
        clearInv.put("length", clearLen);
        if (fnHint != null) clearInv.put("function", fnHint);
        inv.add(clearInv);
        for (CapturedData cd : priorUnits) {
            inv.add(cd.toRestoreOp(fnHint));
        }
        return inv;
    }

    /** set_global_type without a type: mark or unmark the existing data unit as volatile. */
    private List<Map<String, Object>> setGlobalVolatile(
            Map<String, Object> op, Address addr, boolean isVolatile, ProgramAnalyzer.CommitImpact impact)
            throws Exception {
        Data data = ws.program().getListing().getDefinedDataAt(addr);
        if (data == null) {
            throw new ApiError("UNSAFE_GLOBAL_TYPE",
                    "No data is defined at " + addr + "; pass type together with volatile", null);
        }
        boolean old = isVolatile(data);
        setMutability(data, isVolatile);
        String fnHint = ApiError.optStr(op, "function");
        recordDataChange(addr, data.getMaxAddress(), fnHint, impact);
        Map<String, Object> inv = new LinkedHashMap<>();
        inv.put("op", "set_global_type");
        inv.put("target", addr.toString());
        inv.put("volatile", old);
        if (fnHint != null) inv.put("function", fnHint);
        return List.of(inv);
    }

    private void recordDataChange(Address start, Address end, String fnHint, ProgramAnalyzer.CommitImpact impact) {
        if (impact == null) return;
        Map<String, Function> refs = new LinkedHashMap<>();
        addReferencingFunctions(ws.program(), start, end, refs, MAX_AUTO_GLOBAL_REFS);
        for (Function rf : refs.values()) impact.dataOrTypeChangedFuncs.add(rf.getEntryPoint());
        if (fnHint != null) impact.dataOrTypeChangedFuncs.add(ws.resolveFunction(fnHint).getEntryPoint());
    }

    private static boolean isVolatile(Data data) {
        return MutabilitySettingsDefinition.DEF.getChoice(data) == MutabilitySettingsDefinition.VOLATILE;
    }

    private static void setMutability(Data data, boolean isVolatile) {
        if (isVolatile) {
            MutabilitySettingsDefinition.DEF.setChoice(data, MutabilitySettingsDefinition.VOLATILE);
        } else {
            MutabilitySettingsDefinition.DEF.clear(data);
        }
    }

    private List<Map<String, Object>> clearDataOp(Map<String, Object> op) throws Exception {
        Program p = ws.program();
        String target = ApiError.reqStr(op, "target");
        Address addr = ws.parseAddress(target);
        if (addr == null) throw new ApiError("INVALID_ARGUMENT", "Invalid address for clear_data: " + target, null);
        long len = ApiError.reqLong(op, "length", null);
        if (len <= 0) throw new ApiError("INVALID_ARGUMENT", "length must be positive", null);

        Address end;
        try {
            end = addr.addNoWrap(len - 1L);
        } catch (AddressOverflowException ex) {
            throw new ApiError("UNSAFE_GLOBAL_TYPE", "clear_data extends past address space", null);
        }
        MemoryBlock block = p.getMemory().getBlock(addr);
        if (block == null || !block.contains(end) || block.isExecute()) {
            throw new ApiError("UNSAFE_GLOBAL_TYPE", "clear_data target must be in non-executable memory", null);
        }
        if (p.getListing().getInstructions(new AddressSet(addr, end), true).hasNext()) {
            throw new ApiError("UNSAFE_GLOBAL_TYPE", "clear_data range contains decoded instructions", null);
        }

        List<CapturedData> priorUnits = captureDataUnitsInRange(p, addr, end);
        p.getListing().clearCodeUnits(addr, end, false);
        String fnHint = ApiError.optStr(op, "function");
        List<Map<String, Object>> inv = new ArrayList<>(priorUnits.size());
        for (CapturedData cd : priorUnits) {
            inv.add(cd.toRestoreOp(fnHint));
        }
        return inv;
    }

    private Map<String, Object> setSignatureOp(
            Map<String, Object> op, BatchVars vars, ProgramAnalyzer.CommitImpact impact) throws Exception {
        Program p = ws.program();
        Function fn = ws.resolveFunction(ApiError.reqStr(op, "target"));
        String oldSig = fn.getPrototypeString(false, false);
        String oldCc = fn.getCallingConventionName();
        String oldName = fn.getName();
        SourceType oldNameSource = fn.getSymbol().getSource();
        boolean defaultName = oldNameSource == SourceType.DEFAULT;
        // A signature nobody set cannot be restored from text: that would lock it, usually as (void).
        SourceType oldSigSource = fn.getSignatureSource();
        boolean defaultSignature = oldSigSource == SourceType.DEFAULT;
        String newSig = ApiError.reqStr(op, "signature");
        String explicitCc = ApiError.optStr(op, "calling_convention");
        SourceType sigSource = parseSourceType(ApiError.optStr(op, "source_type"), SourceType.USER_DEFINED);
        SourceType nameSource = parseSourceType(ApiError.optStr(op, "name_source_type"), SourceType.USER_DEFINED);

        if (explicitCc != null) {
            List<String> known = new ArrayList<>(p.getFunctionManager().getCallingConventionNames());
            known.add(Function.DEFAULT_CALLING_CONVENTION_STRING);
            known.add(Function.UNKNOWN_CALLING_CONVENTION_STRING);
            if (!known.contains(explicitCc)) {
                throw new ApiError("INVALID_ARGUMENT", "Unknown calling_convention '" + explicitCc
                        + "'. Omit it, or use one of " + String.join(", ", known), null);
            }
        }

        FunctionSignatureParser parser = new FunctionSignatureParser(p.getDataTypeManager(), new TypeNames(p.getDataTypeManager()));
        FunctionDefinition def;
        try {
            def = parser.parse((FunctionSignature) fn.getSignature(), stripCallingConvention(newSig));
        } catch (ParseException ex) {
            throw new ApiError("INVALID_SIGNATURE", ex.getMessage() + functionPointerHint(newSig), null);
        }
        List<Variable> params = new ArrayList<>();
        for (ParameterDefinition pd : def.getArguments()) {
            params.add(new ParameterImpl(pd.getName(), pd.getDataType(), p, sigSource));
        }

        String parsedCc = def.getCallingConventionName();
        String targetCc;
        if (explicitCc != null) {
            targetCc = explicitCc;
        } else if (parsedCc != null && !parsedCc.isBlank()
                && !Function.UNKNOWN_CALLING_CONVENTION_STRING.equals(parsedCc)) {
            targetCc = parsedCc;
        } else if (fn.hasUnknownCallingConventionName()) {
            targetCc = Function.DEFAULT_CALLING_CONVENTION_STRING;
        } else {
            targetCc = null;
        }

        fn.setReturnType(def.getReturnType(), sigSource);
        fn.updateFunction(targetCc, null, params,
                Function.FunctionUpdateType.DYNAMIC_STORAGE_ALL_PARAMS, true, sigSource);
        fn.setVarArgs(def.hasVarArgs());
        fn.setSignatureSource(sigSource);
        if (def.getName() != null && !def.getName().isBlank() && !def.getName().equals(fn.getName())) {
            if (nameSource == SourceType.DEFAULT) {
                fn.setName(null, SourceType.DEFAULT);
            } else {
                fn.setName(def.getName(), nameSource);
            }
        }
        // From here on, these names mean the new parameters, whatever they meant before the batch.
        String fnAddr = fn.getEntryPoint().toString();
        for (ParameterDefinition pd : def.getArguments()) {
            vars.declared.computeIfAbsent(fnAddr, k -> new HashSet<>()).add(pd.getName());
            vars.renamed.getOrDefault(fnAddr, new HashMap<>()).remove(pd.getName());
        }
        if (impact != null) {
            impact.signatureChangedFuncs.add(fn.getEntryPoint());
        }
        Map<String, Object> inverse = new LinkedHashMap<>();
        inverse.put("op", defaultSignature ? "reset_signature" : "set_signature");
        inverse.put("target", fnAddr);
        inverse.put("calling_convention", oldCc == null ? Function.UNKNOWN_CALLING_CONVENTION_STRING : oldCc);
        if (!defaultSignature) {
            inverse.put("signature", oldSig);
            inverse.put("source_type", oldSigSource.name());
            inverse.put("name_source_type", oldNameSource.name());
        } else if (!defaultName) {
            inverse.put("name", oldName);
        }
        return inverse;
    }

    private static SourceType parseSourceType(String raw, SourceType fallback) {
        if (raw == null || raw.isBlank()) return fallback;
        return switch (raw) {
            case "DEFAULT" -> SourceType.DEFAULT;
            case "ANALYSIS" -> SourceType.ANALYSIS;
            case "IMPORTED" -> SourceType.IMPORTED;
            case "USER_DEFINED" -> SourceType.USER_DEFINED;
            default -> throw new ApiError("INVALID_ARGUMENT", "Unsupported source_type: " + raw, null);
        };
    }

    /** Returns a function to the state where the decompiler infers its signature. */
    private Map<String, Object> resetSignatureOp(Map<String, Object> op) throws Exception {
        Function fn = ws.resolveFunction(ApiError.reqStr(op, "target"));
        Map<String, Object> redo = Map.of(
                "op", "set_signature",
                "target", fn.getEntryPoint().toString(),
                "signature", fn.getPrototypeString(false, false),
                "calling_convention", fn.getCallingConventionName());
        fn.updateFunction(ApiError.reqStr(op, "calling_convention"), null, List.of(),
                Function.FunctionUpdateType.DYNAMIC_STORAGE_ALL_PARAMS, true, SourceType.DEFAULT);
        fn.setReturnType(DataType.DEFAULT, SourceType.DEFAULT);
        fn.setVarArgs(false);
        String name = ApiError.optStr(op, "name");
        fn.setName(name, name == null ? SourceType.DEFAULT : SourceType.USER_DEFINED);
        fn.setSignatureSource(SourceType.DEFAULT);
        return redo;
    }

    private List<Map<String, Object>> createFunctionOp(
            Map<String, Object> op, ProgramAnalyzer.CommitImpact impact) {
        Program p = ws.program();
        String target = ApiError.reqStr(op, "target");
        Address addr = ws.parseAddress(target);
        if (addr == null) throw new ApiError("INVALID_ARGUMENT", "Invalid address for create_function: " + target, null);
        String name = ApiError.optStr(op, "name");

        MemoryBlock block = p.getMemory().getBlock(addr);
        if (block == null || !block.isExecute()) {
            throw new ApiError("INVALID_ARGUMENT", "Address " + addr + " is not in executable memory", null);
        }
        if (p.getFunctionManager().getFunctionAt(addr) != null) {
            throw new ApiError("FUNCTION_EXISTS", "Function already exists at " + addr, null);
        }
        Function containing = p.getFunctionManager().getFunctionContaining(addr);
        if (containing != null) {
            throw new ApiError("INVALID_ARGUMENT",
                    "Address " + addr + " is already inside function " + containing.getName() + " @ " + containing.getEntryPoint(), null);
        }

        Symbol label = p.getSymbolTable().getPrimarySymbol(addr);
        boolean unnamedBefore = label == null || label.isDynamic();

        if (p.getListing().getInstructionAt(addr) == null) {
            DisassembleCommand dis = new DisassembleCommand(addr, null, true);
            dis.enableCodeAnalysis(false);
            dis.applyTo(p, TaskMonitor.DUMMY);
            if (p.getListing().getInstructionAt(addr) == null) {
                throw new ApiError("EDIT_FAILED", "No valid instruction to disassemble at " + addr, null);
            }
        }

        SourceType src = name != null ? SourceType.USER_DEFINED : SourceType.ANALYSIS;
        CreateFunctionCmd cmd = new CreateFunctionCmd(name, addr, null, src);
        boolean ok = cmd.applyTo(p, TaskMonitor.DUMMY);
        Function created = cmd.getFunction() != null ? cmd.getFunction() : p.getFunctionManager().getFunctionAt(addr);
        if (!ok || created == null) {
            String detail = cmd.getStatusMsg() != null ? ": " + cmd.getStatusMsg() : "";
            throw new ApiError("EDIT_FAILED", "Could not create function at " + addr + detail, null);
        }
        if (impact != null) {
            impact.codeOrCfgChangedAddrs.add(addr);
        }
        return List.of(Map.of("op", "delete_function", "target", addr.toString(), "drop_label", unnamedBefore));
    }

    private List<Map<String, Object>> deleteFunctionOp(Map<String, Object> op) {
        Program p = ws.program();
        Function fn = ws.resolveFunction(ApiError.reqStr(op, "target"));
        Address entry = fn.getEntryPoint();
        String oldName = fn.getSymbol().getSource() == SourceType.USER_DEFINED ? fn.getName() : null;

        DeleteFunctionCmd cmd = new DeleteFunctionCmd(entry);
        if (!cmd.applyTo(p) || p.getFunctionManager().getFunctionAt(entry) != null) {
            String detail = cmd.getStatusMsg() != null ? ": " + cmd.getStatusMsg() : "";
            throw new ApiError("EDIT_FAILED", "Could not delete function at " + entry + detail, null);
        }
        // Ghidra keeps the function's name as a label; undoing a creation must not leave it behind.
        if (ApiError.optBool(op, "drop_label", false)) {
            for (Symbol symbol : p.getSymbolTable().getSymbols(entry)) {
                if (!symbol.isDynamic()) symbol.delete();
            }
        }
        Map<String, Object> inv = new LinkedHashMap<>();
        inv.put("op", "create_function");
        inv.put("target", entry.toString());
        if (oldName != null) inv.put("name", oldName);
        return List.of(inv);
    }

    private Map<String, Object> applyComment(Map<String, Object> op, BatchVars vars) throws Exception {
        String ctype = ApiError.optStr(op, "comment_type");
        if (ctype == null) ctype = "function";
        String target = ApiError.reqStr(op, "target");
        String text = ApiError.reqRawStr(op, "text");
        String normalizedText = text.isEmpty() ? null : text;

        if ("var".equals(ctype)) {
            Function fn = ws.resolveFunction(target);
            String fnAddr = fn.getEntryPoint().toString();
            String requestedVar = ApiError.reqStr(op, "var_name");
            VarHandle vh = resolveVar(fn, requestedVar, vars);
            String old = vh.comment();
            boolean unstored = vh.unstored();
            vh.setComment(normalizedText);
            if (unstored) return resetVarOp(fnAddr, vh.name(), vh.name());
            return Map.of("op", "set_comment", "comment_type", "var", "target", fnAddr,
                    "var_name", vh.name(), "text", old == null ? "" : old);
        }
        if ("function".equals(ctype) || "plate".equals(ctype)) {
            Function fn = ws.resolveFunction(target);
            String old = fn.getComment();
            fn.setComment(normalizedText);
            return Map.of("op", "set_comment", "comment_type", ctype, "target", fn.getEntryPoint().toString(),
                    "text", old == null ? "" : old);
        }
        CommentType ghidraType = switch (ctype) {
            case "pre" -> CommentType.PRE;
            case "eol" -> CommentType.EOL;
            default -> throw new ApiError("INVALID_ARGUMENT",
                    "comment_type must be function, plate, pre, eol, or var", null);
        };
        Address addr = ws.parseAddress(target);
        if (addr == null) throw new ApiError("INVALID_ARGUMENT", "Invalid address for comment: " + target, null);
        CodeUnit cu = ws.program().getListing().getCodeUnitAt(addr);
        if (cu == null) throw new ApiError("NOT_FOUND", "No code unit at " + addr, null);
        String old = cu.getComment(ghidraType);
        cu.setComment(ghidraType, normalizedText);
        return Map.of("op", "set_comment", "comment_type", ctype, "target", addr.toString(),
                "text", old == null ? "" : old);
    }

    private List<Map<String, Object>> overrideCallsiteOp(
            Map<String, Object> op, ProgramAnalyzer.CommitImpact impact) throws Exception {
        Program p = ws.program();
        String callsiteStr = ApiError.reqStr(op, "callsite");
        Address callsiteAddr = ws.parseAddress(callsiteStr);
        if (callsiteAddr == null) {
            throw new ApiError("INVALID_ARGUMENT", "Invalid callsite address: " + callsiteStr, null);
        }
        String fnHint = ApiError.optStr(op, "function");
        Function fn = fnHint != null ? ws.resolveFunction(fnHint)
                : p.getFunctionManager().getFunctionContaining(callsiteAddr);
        if (fn == null) {
            throw new ApiError("FUNCTION_NOT_FOUND", "No function contains callsite " + callsiteAddr, null);
        }
        if (p.getListing().getInstructionAt(callsiteAddr) == null) {
            throw new ApiError("NOT_FOUND", "No instruction at callsite " + callsiteAddr, null);
        }
        String sigText = ApiError.reqStr(op, "signature");
        FunctionSignatureParser parser = new FunctionSignatureParser(p.getDataTypeManager(), new TypeNames(p.getDataTypeManager()));
        FunctionDefinition def;
        try {
            def = parser.parse(null, stripCallingConvention(sigText));
        } catch (ParseException ex) {
            throw new ApiError("INVALID_SIGNATURE", ex.getMessage() + functionPointerHint(sigText), null);
        }
        HighFunctionDBUtil.writeOverride(fn, callsiteAddr, def);
        if (impact != null) {
            impact.signatureChangedFuncs.add(fn.getEntryPoint());
        }
        return List.of();
    }

    private List<Map<String, Object>> setFunctionFlagsOp(
            Map<String, Object> op, ProgramAnalyzer.CommitImpact impact) {
        Program p = ws.program();
        Function fn = ws.resolveFunction(ApiError.reqStr(op, "target"));
        boolean hasNoReturn = op.get("no_return") != null;
        boolean hasInline = op.get("inline") != null;
        boolean hasCallFixup = op.get("call_fixup") != null;
        boolean hasThunkTarget = op.get("thunk_target") != null;
        if (!hasNoReturn && !hasInline && !hasCallFixup && !hasThunkTarget) {
            throw new ApiError("INVALID_ARGUMENT",
                    "set_function_flags requires at least one of no_return, inline, call_fixup, thunk_target", null);
        }

        Map<String, Object> inv = new LinkedHashMap<>();
        inv.put("op", "set_function_flags");
        inv.put("target", fn.getEntryPoint().toString());
        if (hasNoReturn) {
            boolean oldVal = fn.hasNoReturn();
            boolean newVal = ApiError.optBool(op, "no_return", oldVal);
            fn.setNoReturn(newVal);
            inv.put("no_return", oldVal);
            if (impact != null && oldVal != newVal) {
                impact.noReturnToggledFuncs.add(fn.getEntryPoint());
            }
        }
        if (hasInline) {
            boolean oldVal = fn.isInline();
            boolean newVal = ApiError.optBool(op, "inline", oldVal);
            fn.setInline(newVal);
            inv.put("inline", oldVal);
            if (impact != null) {
                impact.flagsChangedFuncs.add(fn.getEntryPoint());
            }
        }
        if (hasCallFixup) {
            String oldFixup = fn.getCallFixup();
            String rawFixup = ApiError.reqRawStr(op, "call_fixup").trim();
            if (rawFixup.isEmpty()) {
                fn.setCallFixup(null);
            } else {
                String[] known = p.getCompilerSpec().getPcodeInjectLibrary().getCallFixupNames();
                if (known == null || !Set.of(known).contains(rawFixup)) {
                    throw new ApiError("INVALID_ARGUMENT", "Unknown call_fixup '" + rawFixup
                            + "'. Valid fixups: " + (known == null ? "[]" : String.join(", ", known)), null);
                }
                fn.setCallFixup(rawFixup);
            }
            inv.put("call_fixup", oldFixup == null ? "" : oldFixup);
            if (impact != null) {
                impact.flagsChangedFuncs.add(fn.getEntryPoint());
            }
        }
        if (hasThunkTarget) {
            Function oldThunk = fn.getThunkedFunction(false);
            String rawThunk = ApiError.reqRawStr(op, "thunk_target").trim();
            if (rawThunk.isEmpty()) {
                fn.setThunkedFunction(null);
            } else {
                Function targetFn = ws.resolveFunction(rawThunk);
                if (targetFn.getEntryPoint().equals(fn.getEntryPoint())) {
                    throw new ApiError("INVALID_ARGUMENT", "Function cannot thunk itself", null);
                }
                fn.setThunkedFunction(targetFn);
            }
            inv.put("thunk_target", oldThunk == null ? "" : oldThunk.getEntryPoint().toString());
            if (impact != null) {
                impact.flagsChangedFuncs.add(fn.getEntryPoint());
            }
        }
        return List.of(inv);
    }

    /** Changes how one instruction's flow is read, e.g. call_return for a tail jump through a pointer. */
    private Map<String, Object> setFlowOverrideOp(Map<String, Object> op, ProgramAnalyzer.CommitImpact impact) {
        Address addr = ws.parseAddress(ApiError.reqStr(op, "address"));
        Instruction ins = addr == null ? null : ws.program().getListing().getInstructionAt(addr);
        if (ins == null) {
            throw new ApiError("INVALID_ARGUMENT", "No instruction starts at " + op.get("address"), null);
        }
        String flow = ApiError.reqStr(op, "flow");
        FlowOverride next;
        try {
            next = FlowOverride.valueOf(flow.toUpperCase(Locale.ROOT));
        } catch (IllegalArgumentException ex) {
            throw new ApiError("INVALID_ARGUMENT", "flow must be none, branch, call, call_return, or return", null);
        }
        FlowOverride old = ins.getFlowOverride();
        ins.setFlowOverride(next);
        if (impact != null) impact.codeOrCfgChangedAddrs.add(addr);
        return Map.of("op", "set_flow_override", "address", addr.toString(), "flow", old.name().toLowerCase(Locale.ROOT));
    }

    private List<Map<String, Object>> manageXrefOp(
            Map<String, Object> op, ProgramAnalyzer.CommitImpact impact) {
        Program p = ws.program();
        String action = ApiError.reqStr(op, "action");
        if (!List.of("add", "remove").contains(action)) {
            throw new ApiError("INVALID_ARGUMENT", "manage_xref action must be add or remove", null);
        }
        Address fromAddr = ws.parseAddress(ApiError.reqStr(op, "from"));
        Address toAddr = ws.parseAddress(ApiError.reqStr(op, "to"));
        if (fromAddr == null || toAddr == null) {
            throw new ApiError("INVALID_ARGUMENT", "manage_xref from and to must be valid addresses", null);
        }
        int opIndex = ApiError.optInt(op, "operand_index", -1, -1, 15);
        String refTypeName = ApiError.optStr(op, "ref_type");
        var refMgr = p.getReferenceManager();

        if ("add".equals(action)) {
            if (refTypeName == null) {
                throw new ApiError("INVALID_ARGUMENT", "ref_type is required when manage_xref action is add", null);
            }
            RefType rt = parseRefType(refTypeName);
            Reference created = refMgr.addMemoryReference(fromAddr, toAddr, rt, SourceType.USER_DEFINED, opIndex);
            if (created == null) {
                throw new ApiError("EDIT_FAILED", "Could not create reference from " + fromAddr + " to " + toAddr, null);
            }
            if (impact != null) {
                impact.codeOrCfgChangedAddrs.add(fromAddr);
            }
            return List.of(Map.of(
                    "op", "manage_xref",
                    "action", "remove",
                    "from", fromAddr.toString(),
                    "to", toAddr.toString(),
                    "operand_index", opIndex,
                    "ref_type", created.getReferenceType().getName()));
        }

        RefType filterType = refTypeName == null ? null : parseRefType(refTypeName);
        List<Reference> matched = new ArrayList<>();
        for (Reference r : refMgr.getReferencesFrom(fromAddr)) {
            if (!r.getToAddress().equals(toAddr)) continue;
            if (op.get("operand_index") != null && r.getOperandIndex() != opIndex) continue;
            if (filterType != null && r.getReferenceType() != filterType) continue;
            matched.add(r);
        }
        if (matched.isEmpty()) {
            throw new ApiError("NOT_FOUND", "No matching reference from " + fromAddr + " to " + toAddr, null);
        }
        List<Map<String, Object>> inv = new ArrayList<>(matched.size());
        for (Reference r : matched) {
            refMgr.delete(r);
            inv.add(Map.of(
                    "op", "manage_xref",
                    "action", "add",
                    "from", r.getFromAddress().toString(),
                    "to", r.getToAddress().toString(),
                    "operand_index", r.getOperandIndex(),
                    "ref_type", r.getReferenceType().getName()));
        }
        if (impact != null) {
            impact.codeOrCfgChangedAddrs.add(fromAddr);
        }
        return inv;
    }

    private List<Map<String, Object>> setEquateOp(Map<String, Object> op) {
        Program p = ws.program();
        String addrStr = ApiError.reqStr(op, "address");
        Address addr = ws.parseAddress(addrStr);
        if (addr == null) throw new ApiError("INVALID_ARGUMENT", "Invalid address for set_equate: " + addrStr, null);
        if (op.get("operand_index") == null) {
            throw new ApiError("INVALID_ARGUMENT", "operand_index must be an integer 0..15", null);
        }
        int opIdx = ApiError.optInt(op, "operand_index", -1, 0, 15);
        String name = ApiError.reqRawStr(op, "name").trim();
        CodeUnit cu = p.getListing().getCodeUnitAt(addr);
        if (cu == null) throw new ApiError("NOT_FOUND", "No instruction or data at " + addr, null);
        if (opIdx >= cu.getNumOperands()) {
            throw new ApiError("INVALID_ARGUMENT", "operand_index " + opIdx + " out of range for " + addr
                    + " (operands=" + cu.getNumOperands() + ")", null);
        }
        EquateTable eqTable = p.getEquateTable();
        List<Equate> existingList = List.copyOf(eqTable.getEquates(addr, opIdx));
        Equate firstOld = existingList.isEmpty() ? null : existingList.getFirst();

        if (name.isEmpty()) {
            for (Equate eq : existingList) {
                eq.removeReference(addr, opIdx);
                if (eq.getReferenceCount() == 0) eqTable.removeEquate(eq.getName());
            }
            if (firstOld == null) return List.of();
            return List.of(Map.of(
                    "op", "set_equate",
                    "address", addr.toString(),
                    "operand_index", opIdx,
                    "name", firstOld.getName(),
                    "value", firstOld.getValue()));
        }

        long eqVal;
        if (op.get("value") != null) {
            eqVal = parseFlexibleLong(op.get("value"), "value");
        } else {
            Scalar scalar = cu.getScalar(opIdx);
            if (scalar == null && cu instanceof Instruction ins) {
                for (Object obj : ins.getOpObjects(opIdx)) {
                    if (obj instanceof Scalar s) {
                        scalar = s;
                        break;
                    }
                }
            }
            if (scalar == null) {
                throw new ApiError("INVALID_ARGUMENT",
                        "Operand " + opIdx + " at " + addr + " has no scalar constant; pass value explicitly", null);
            }
            eqVal = scalar.getValue();
        }

        for (Equate eq : existingList) {
            eq.removeReference(addr, opIdx);
            if (eq.getReferenceCount() == 0 && !eq.getName().equals(name)) {
                eqTable.removeEquate(eq.getName());
            }
        }
        Equate eq = eqTable.getEquate(name);
        if (eq != null && eq.getValue() != eqVal) {
            throw new ApiError("INVALID_ARGUMENT",
                    "Equate '" + name + "' already exists with value 0x" + Long.toHexString(eq.getValue()), null);
        }
        if (eq == null) {
            try {
                eq = eqTable.createEquate(name, eqVal);
            } catch (Exception ex) {
                throw new ApiError("INVALID_ARGUMENT", "Cannot create equate '" + name + "': " + ex.getMessage(), null);
            }
        }
        eq.addReference(addr, opIdx);

        Map<String, Object> inv = new LinkedHashMap<>();
        inv.put("op", "set_equate");
        inv.put("address", addr.toString());
        inv.put("operand_index", opIdx);
        inv.put("name", firstOld == null ? "" : firstOld.getName());
        if (firstOld != null) inv.put("value", firstOld.getValue());
        return List.of(inv);
    }

    private List<Map<String, Object>> setCustomSignatureOp(
            Map<String, Object> op, BatchVars vars, ProgramAnalyzer.CommitImpact impact) throws Exception {
        Program p = ws.program();
        Function fn = ws.resolveFunction(ApiError.reqStr(op, "target"));
        DataType retType = parseType(ApiError.reqStr(op, "return_type"));
        String retStorageSpec = ApiError.optStr(op, "return_storage");
        VariableStorage retStorage;
        if ("void".equals(retType.getName())
                && (retStorageSpec == null || "void".equalsIgnoreCase(retStorageSpec))) {
            retStorage = VariableStorage.VOID_STORAGE;
        } else {
            if (retStorageSpec == null) {
                throw new ApiError("INVALID_ARGUMENT", "return_storage is required for non-void return_type", null);
            }
            retStorage = parseCustomStorage(p, retStorageSpec);
        }

        String explicitCc = ApiError.optStr(op, "calling_convention");
        boolean varargs = ApiError.optBool(op, "varargs", false);
        String newName = ApiError.optStr(op, "name");

        List<Variable> params = new ArrayList<>();
        if (op.containsKey("parameters")) {
            throw new ApiError("INVALID_ARGUMENT", "set_custom_signature takes 'params', not 'parameters'", null);
        }
        Object rawParams = op.get("params");
        if (rawParams != null) {
            if (!(rawParams instanceof List<?> list)) {
                throw new ApiError("INVALID_ARGUMENT", "params must be an array", null);
            }
            for (int i = 0; i < list.size(); i++) {
                if (!(list.get(i) instanceof Map<?, ?> pm)) {
                    throw new ApiError("INVALID_ARGUMENT", "params[" + i + "] must be an object", null);
                }
                @SuppressWarnings("unchecked")
                Map<String, Object> pMap = (Map<String, Object>) pm;
                String pName = ApiError.reqStr(pMap, "name");
                DataType pType = parseType(ApiError.reqStr(pMap, "type"));
                VariableStorage pStorage = parseCustomStorage(p, ApiError.reqStr(pMap, "storage"));
                params.add(new ParameterImpl(pName, pType, pStorage, p, SourceType.USER_DEFINED));
            }
        }

        String targetCc;
        if (explicitCc != null) {
            List<String> known = new ArrayList<>(p.getFunctionManager().getCallingConventionNames());
            known.add(Function.DEFAULT_CALLING_CONVENTION_STRING);
            known.add(Function.UNKNOWN_CALLING_CONVENTION_STRING);
            if (!known.contains(explicitCc)) {
                throw new ApiError("INVALID_ARGUMENT", "Unknown calling_convention '" + explicitCc + "'", null);
            }
            targetCc = explicitCc;
        } else if (fn.hasUnknownCallingConventionName()) {
            targetCc = Function.DEFAULT_CALLING_CONVENTION_STRING;
        } else {
            targetCc = null;
        }

        fn.setCustomVariableStorage(true);
        ReturnParameterImpl retParam = new ReturnParameterImpl(retType, retStorage, p);
        fn.updateFunction(targetCc, retParam, params,
                Function.FunctionUpdateType.CUSTOM_STORAGE, true, SourceType.USER_DEFINED);
        fn.setVarArgs(varargs);
        fn.setSignatureSource(SourceType.USER_DEFINED);
        if (newName != null && !newName.equals(fn.getName())) {
            fn.setName(newName, SourceType.USER_DEFINED);
        }

        String fnAddr = fn.getEntryPoint().toString();
        for (Variable param : params) {
            vars.declared.computeIfAbsent(fnAddr, k -> new HashSet<>()).add(param.getName());
            vars.renamed.getOrDefault(fnAddr, new HashMap<>()).remove(param.getName());
        }
        if (impact != null) {
            impact.signatureChangedFuncs.add(fn.getEntryPoint());
        }
        return List.of();
    }

    private List<Map<String, Object>> setUnionFieldOp(
            Map<String, Object> op, ProgramAnalyzer.CommitImpact impact) throws Exception {
        Program p = ws.program();
        Function fn = ws.resolveFunction(ApiError.reqStr(op, "function"));
        Address opAddr = ws.parseAddress(ApiError.reqStr(op, "address"));
        if (opAddr == null) {
            throw new ApiError("INVALID_ARGUMENT", "Invalid address for set_union_field", null);
        }
        DataType rawUnion = parseType(ApiError.reqStr(op, "union_type"));
        Union union = unwrapUnion(rawUnion);
        if (union == null) {
            throw new ApiError("INVALID_TYPE", "Type is not a union: " + rawUnion.getPathName(), null);
        }
        int ordinal = resolveUnionOrdinal(union, op.get("field"));
        int explicitSlot = op.get("slot") == null ? Integer.MIN_VALUE : ApiError.optInt(op, "slot", -1, -1, 15);

        ProgramWorkspace.LiveDecompile live = ws.decompileFresh(fn, DECOMPILE_TIMEOUT_SEC);
        if (!"complete".equals(live.status()) || live.highFunction() == null) {
            throw new ApiError("EDIT_FAILED", "Could not decompile " + fn.getName() + " for set_union_field", null);
        }
        HighFunction hf = live.highFunction();
        ArrayList<PcodeOp> opsAtAddr = new ArrayList<>();
        DynamicHash.gatherOpsAtAddress(opsAtAddr, hf, opAddr);
        if (opsAtAddr.isEmpty()) {
            throw new ApiError("NOT_FOUND", "No P-code op at " + opAddr + " in " + fn.getName(), null);
        }
        DynamicHash chosen = pickDynamicHash(opsAtAddr, hf, explicitSlot);
        if (chosen == null || chosen.getHash() == 0L) {
            throw new ApiError("EDIT_FAILED", "Could not compute DynamicHash for op at " + opAddr, null);
        }
        HighFunctionDBUtil.writeUnionFacet(
                fn, union, ordinal, chosen.getAddress(), chosen.getHash(), SourceType.USER_DEFINED);
        if (impact != null) {
            impact.dataOrTypeChangedFuncs.add(fn.getEntryPoint());
        }
        return List.of();
    }

    private List<Map<String, Object>> fixCodeUnitOp(
            Map<String, Object> op, ProgramAnalyzer.CommitImpact impact) throws Exception {
        Program p = ws.program();
        String action = ApiError.reqStr(op, "action");
        switch (action) {
            case "disassemble" -> {
                Address addr = ws.parseAddress(ApiError.reqStr(op, "target"));
                if (addr == null) throw new ApiError("INVALID_ARGUMENT", "Invalid address for disassemble", null);
                MemoryBlock blk = p.getMemory().getBlock(addr);
                if (blk == null || !blk.isExecute()) {
                    throw new ApiError("INVALID_ARGUMENT", "Address " + addr + " is not in executable memory", null);
                }
                boolean clearExisting = ApiError.optBool(op, "clear_existing", false);
                if (clearExisting && p.getListing().getInstructionAt(addr) == null) {
                    CodeUnit cu = p.getListing().getCodeUnitAt(addr);
                    Address clearEnd = cu != null ? cu.getMaxAddress() : addr;
                    p.getListing().clearCodeUnits(addr, clearEnd, false);
                }
                DisassembleCommand cmd = new DisassembleCommand(addr, null, true);
                cmd.enableCodeAnalysis(false);
                if (!cmd.applyTo(p, TaskMonitor.DUMMY) || p.getListing().getInstructionAt(addr) == null) {
                    throw new ApiError("EDIT_FAILED", "Failed to disassemble at " + addr
                            + (cmd.getStatusMsg() != null ? ": " + cmd.getStatusMsg() : ""), null);
                }
                if (impact != null) impact.codeOrCfgChangedAddrs.add(addr);
                return List.of();
            }
            case "clear" -> {
                Address addr = ws.parseAddress(ApiError.reqStr(op, "target"));
                if (addr == null) throw new ApiError("INVALID_ARGUMENT", "Invalid address for clear", null);
                long len = ApiError.reqLong(op, "length", null);
                if (len <= 0 || len > 1_048_576) {
                    throw new ApiError("INVALID_ARGUMENT", "length must be between 1 and 1048576", null);
                }
                Address end = addr.addNoWrap(len - 1L);
                MemoryBlock blk = p.getMemory().getBlock(addr);
                if (blk == null || !blk.contains(end)) {
                    throw new ApiError("INVALID_ARGUMENT", "Clear range extends outside memory block", null);
                }
                p.getListing().clearCodeUnits(addr, end, false);
                if (impact != null) impact.codeOrCfgChangedAddrs.add(addr);
                return List.of();
            }
            case "create_array" -> {
                Address addr = ws.parseAddress(ApiError.reqStr(op, "target"));
                if (addr == null) throw new ApiError("INVALID_ARGUMENT", "Invalid address for create_array", null);
                DataType elem = parseType(ApiError.reqStr(op, "element_type"));
                int elemLen = elem.getLength();
                if (elemLen <= 0) {
                    throw new ApiError("UNSAFE_GLOBAL_TYPE", "Array element_type must have fixed positive size", null);
                }
                int count = ApiError.optInt(op, "count", -1, 1, 65_536);
                if (op.get("count") == null) {
                    throw new ApiError("INVALID_ARGUMENT", "count must be between 1 and 65536", null);
                }
                long totalLen = (long) elemLen * count;
                Address end = addr.addNoWrap(totalLen - 1L);
                MemoryBlock blk = p.getMemory().getBlock(addr);
                if (blk == null || !blk.contains(end) || blk.isExecute()) {
                    throw new ApiError("UNSAFE_GLOBAL_TYPE", "create_array target must be in non-executable memory", null);
                }
                if (p.getListing().getInstructions(new AddressSet(addr, end), true).hasNext()) {
                    throw new ApiError("UNSAFE_GLOBAL_TYPE", "create_array range contains instructions", null);
                }
                boolean allowResize = ApiError.optBool(op, "allow_resize", false);
                if (!allowResize && p.getListing().getDefinedData(new AddressSet(addr, end), true).hasNext()) {
                    throw new ApiError("UNSAFE_GLOBAL_TYPE",
                            "Array overlaps existing defined data; pass allow_resize=true to replace", null);
                }
                p.getListing().clearCodeUnits(addr, end, false);
                CreateArrayCmd cmd = new CreateArrayCmd(addr, count, elem, elemLen);
                if (!cmd.applyTo(p)) {
                    throw new ApiError("EDIT_FAILED", "create_array failed: " + cmd.getStatusMsg(), null);
                }
                if (impact != null) {
                    Map<String, Function> refs = new LinkedHashMap<>();
                    addReferencingFunctions(p, addr, end, refs, MAX_AUTO_GLOBAL_REFS);
                    for (Function rf : refs.values()) impact.dataOrTypeChangedFuncs.add(rf.getEntryPoint());
                }
                return List.of();
            }
            case "set_function_body" -> {
                Function fn = ws.resolveFunction(ApiError.reqStr(op, "target"));
                List<Map<String, Object>> ranges = ApiError.reqMapList(op, "ranges", 64);
                AddressSet body = new AddressSet();
                for (Map<String, Object> r : ranges) {
                    Address start = ws.parseAddress(ApiError.reqStr(r, "start"));
                    Address end = ws.parseAddress(ApiError.reqStr(r, "end"));
                    if (start == null || end == null || start.compareTo(end) > 0) {
                        throw new ApiError("INVALID_ARGUMENT", "Invalid address range in set_function_body", null);
                    }
                    MemoryBlock blk = p.getMemory().getBlock(start);
                    if (blk == null || !blk.contains(end) || !blk.isExecute()) {
                        throw new ApiError("INVALID_ARGUMENT",
                                "Function body range [" + start + ".." + end + "] must be in executable memory", null);
                    }
                    body.addRange(start, end);
                }
                if (!body.contains(fn.getEntryPoint())) {
                    throw new ApiError("INVALID_ARGUMENT",
                            "Function body must contain entry point " + fn.getEntryPoint(), null);
                }
                fn.setBody(body);
                if (impact != null) impact.codeOrCfgChangedAddrs.add(fn.getEntryPoint());
                return List.of();
            }
            default -> throw new ApiError("INVALID_ARGUMENT",
                    "fix_code_unit action must be disassemble, clear, create_array, or set_function_body", null);
        }
    }

    private static RefType parseRefType(String raw) {
        return switch (raw.toUpperCase(Locale.ROOT)) {
            case "UNCONDITIONAL_CALL" -> RefType.UNCONDITIONAL_CALL;
            case "COMPUTED_CALL" -> RefType.COMPUTED_CALL;
            case "CONDITIONAL_CALL" -> RefType.CONDITIONAL_CALL;
            case "UNCONDITIONAL_JUMP" -> RefType.UNCONDITIONAL_JUMP;
            case "COMPUTED_JUMP" -> RefType.COMPUTED_JUMP;
            case "CONDITIONAL_JUMP" -> RefType.CONDITIONAL_JUMP;
            case "CALL_OVERRIDE_UNCONDITIONAL" -> RefType.CALL_OVERRIDE_UNCONDITIONAL;
            case "JUMP_OVERRIDE_UNCONDITIONAL" -> RefType.JUMP_OVERRIDE_UNCONDITIONAL;
            case "DATA" -> RefType.DATA;
            case "DATA_IND" -> RefType.DATA_IND;
            case "READ" -> RefType.READ;
            case "WRITE" -> RefType.WRITE;
            case "READ_WRITE" -> RefType.READ_WRITE;
            case "PARAM" -> RefType.PARAM;
            case "THUNK" -> RefType.THUNK;
            case "EXTERNAL_REF" -> RefType.EXTERNAL_REF;
            case "FALL_THROUGH" -> RefType.FALL_THROUGH;
            case "TERMINATOR" -> RefType.TERMINATOR;
            default -> throw new ApiError("INVALID_ARGUMENT", "Unsupported ref_type: " + raw, null);
        };
    }

    private static long parseFlexibleLong(Object raw, String key) {
        if (raw instanceof Number n) {
            double d = n.doubleValue();
            if (!Double.isFinite(d) || Math.rint(d) != d) {
                throw new ApiError("INVALID_ARGUMENT", key + " must be an integer", null);
            }
            return raw instanceof BigInteger bi ? bi.longValue() : n.longValue();
        }
        if (raw instanceof String s && !s.isBlank()) {
            String text = s.trim();
            try {
                if (text.startsWith("0x") || text.startsWith("0X")) {
                    return Long.parseUnsignedLong(text.substring(2), 16);
                }
                return Long.parseLong(text, 10);
            } catch (NumberFormatException ex) {
                throw new ApiError("INVALID_ARGUMENT", key + " has invalid integer: " + text, null);
            }
        }
        throw new ApiError("INVALID_ARGUMENT", key + " must be an integer or hex string", null);
    }

    private static VariableStorage parseCustomStorage(Program p, String spec) throws Exception {
        String trimmed = spec.trim();
        Register reg = p.getRegister(trimmed);
        if (reg == null) reg = p.getRegister(trimmed.toUpperCase(Locale.ROOT));
        if (reg != null) {
            return new VariableStorage(p, reg);
        }
        VariableStorage storage = VariableStorage.deserialize(p, trimmed);
        if (storage == null || storage.isBadStorage() || !storage.isValid()) {
            throw new ApiError("INVALID_ARGUMENT", "Invalid VariableStorage specification: " + spec, null);
        }
        return storage;
    }

    private static Union unwrapUnion(DataType dt) {
        DataType cur = dt;
        for (int i = 0; i < 8 && cur != null; i++) {
            if (cur instanceof Union u) return u;
            if (cur instanceof Pointer ptr) cur = ptr.getDataType();
            else if (cur instanceof TypeDef td) cur = td.getBaseDataType();
            else break;
        }
        return null;
    }

    private static int resolveUnionOrdinal(Union union, Object rawField) {
        int count = union.getNumComponents();
        if (rawField instanceof Number n) {
            int ord = n.intValue();
            if (ord < 0 || ord >= count) {
                throw new ApiError("INVALID_ARGUMENT", "Union field ordinal out of range: " + ord, null);
            }
            return ord;
        }
        if (rawField instanceof String s && !s.isBlank()) {
            String target = s.trim();
            for (var comp : union.getComponents()) {
                if (target.equals(comp.getFieldName()) || target.equals(comp.getDefaultFieldName())) {
                    return comp.getOrdinal();
                }
            }
            throw new ApiError("INVALID_ARGUMENT", "Union '" + union.getName() + "' has no field named '" + target + "'", null);
        }
        throw new ApiError("INVALID_ARGUMENT", "field must be a union field name or integer ordinal", null);
    }

    private static DynamicHash pickDynamicHash(List<PcodeOp> opsAtAddr, HighFunction hf, int explicitSlot) {
        if (explicitSlot != Integer.MIN_VALUE) {
            for (PcodeOp pcodeOp : opsAtAddr) {
                if (explicitSlot >= -1 && explicitSlot < pcodeOp.getNumInputs()) {
                    DynamicHash dh = new DynamicHash(pcodeOp, explicitSlot, hf);
                    if (dh.getHash() != 0L) return dh;
                }
            }
            return null;
        }
        for (PcodeOp pcodeOp : opsAtAddr) {
            int opcode = pcodeOp.getOpcode();
            if (opcode == PcodeOp.PTRSUB || opcode == PcodeOp.PTRADD || opcode == PcodeOp.LOAD || opcode == PcodeOp.STORE) {
                for (int slot = 0; slot < pcodeOp.getNumInputs(); slot++) {
                    if (pcodeOp.getInput(slot) != null && !pcodeOp.getInput(slot).isConstant()) {
                        DynamicHash dh = new DynamicHash(pcodeOp, slot, hf);
                        if (dh.getHash() != 0L) return dh;
                    }
                }
            }
        }
        for (PcodeOp pcodeOp : opsAtAddr) {
            for (int slot = -1; slot < pcodeOp.getNumInputs(); slot++) {
                DynamicHash dh = new DynamicHash(pcodeOp, slot, hf);
                if (dh.getHash() != 0L) return dh;
            }
        }
        return null;
    }

    private static DataType unwrapStructPointer(DataType dt) {
        DataType cur = dt;
        for (int i = 0; i < 8 && cur != null; i++) {
            if (cur instanceof Pointer ptr) cur = ptr.getDataType();
            else if (cur instanceof TypeDef td) cur = td.getBaseDataType();
            else break;
        }
        return cur instanceof Structure ? cur : null;
    }

    private static Map<String, Function> findFunctionsReferencingTypes(
            Program p, Set<String> targetTypePaths, int maxFuncs) {
        if (targetTypePaths == null || targetTypePaths.isEmpty()) return Map.of();
        Map<String, Function> out = new LinkedHashMap<>();
        FunctionIterator it = p.getFunctionManager().getFunctions(true);
        while (it.hasNext() && out.size() < maxFuncs) {
            Function fn = it.next();
            if (InspectService.isExternalFunction(p, fn)) continue;
            if (typeMatchesSet(fn.getReturnType(), targetTypePaths)) {
                out.put(fn.getEntryPoint().toString(), fn);
                continue;
            }
            for (Variable v : fn.getAllVariables()) {
                if (typeMatchesSet(v.getDataType(), targetTypePaths)) {
                    out.put(fn.getEntryPoint().toString(), fn);
                    break;
                }
            }
        }
        DataIterator dIt = p.getListing().getDefinedData(true);
        while (dIt.hasNext() && out.size() < maxFuncs) {
            Data d = dIt.next();
            if (typeMatchesSet(d.getDataType(), targetTypePaths)) {
                addReferencingFunctions(p, d.getAddress(), d.getMaxAddress(), out, maxFuncs - out.size());
            }
        }
        return out;
    }

    private static boolean typeMatchesSet(DataType dt, Set<String> paths) {
        DataType cur = dt;
        for (int i = 0; i < 8 && cur != null; i++) {
            if (paths.contains(cur.getPathName())) return true;
            if (cur instanceof Pointer ptr) cur = ptr.getDataType();
            else if (cur instanceof Array arr) cur = arr.getDataType();
            else if (cur instanceof TypeDef td) cur = td.getBaseDataType();
            else break;
        }
        return false;
    }

    /** Records where each variable named by the batch lives, before any edit can rename it. */
    private void snapshotVariables(List<Map<String, Object>> ops, PreResolution pre, BatchVars vars) throws Exception {
        for (editIndex = 0; editIndex < ops.size(); editIndex++) {
            Map<String, Object> op = ops.get(editIndex);
            String kind = ApiError.reqStr(op, "op");
            boolean varComment = "set_comment".equals(kind) && "var".equals(ApiError.optStr(op, "comment_type"));
            if (!varComment && !"rename_var".equals(kind) && !"set_var_type".equals(kind)) continue;
            Function fn = resolvePreFunction(ApiError.reqStr(op, varComment ? "target" : "function"), pre);
            if (fn == null || vars.before.containsKey(fn.getEntryPoint().toString())) continue;

            Map<String, VarIdentity> seen = new LinkedHashMap<>();
            for (HighSymbol hs : localSymbols(fn)) seen.put(hs.getName(), VarIdentity.of(hs));
            for (Variable v : fn.getAllVariables()) seen.putIfAbsent(v.getName(), null);
            vars.before.put(fn.getEntryPoint().toString(), seen);
        }
        editIndex = -1;
    }

    private Set<String> variableNames(Function fn) throws Exception {
        Set<String> names = new HashSet<>();
        for (HighSymbol hs : localSymbols(fn)) names.add(hs.getName());
        for (Variable v : fn.getAllVariables()) names.add(v.getName());
        return names;
    }

    private List<HighSymbol> localSymbols(Function fn) throws Exception {
        var d = ws.decompileFresh(fn, DECOMPILE_TIMEOUT_SEC);
        List<HighSymbol> out = new ArrayList<>();
        if ("complete".equals(d.status()) && d.highFunction() != null
                && d.highFunction().getLocalSymbolMap() != null) {
            d.highFunction().getLocalSymbolMap().getSymbols().forEachRemaining(hs -> {
                if (!hs.isGlobal()) out.add(hs);
            });
        }
        return out;
    }

    /**
     * A var_name means the variable the caller saw before the batch, or one the batch itself named.
     * Decompiler names such as uVar1 move to other variables after an edit, so the variable itself is followed.
     */
    private VarHandle resolveVar(Function fn, String requested, BatchVars vars) throws Exception {
        String fnAddr = fn.getEntryPoint().toString();
        String renamed = vars.renamed.getOrDefault(fnAddr, Map.of()).get(requested);
        Map<String, VarIdentity> seen = vars.before.get(fnAddr);
        String name = renamed != null ? renamed : requested;
        boolean declared = vars.declared.getOrDefault(fnAddr, Set.of()).contains(requested);
        VarIdentity identity = renamed != null || declared || seen == null ? null : seen.get(requested);

        if (identity != null) {
            HighSymbol same = identity.findIn(localSymbols(fn));
            // A name this batch already gave to a variable means two earlier variables have merged.
            if (same == null || vars.renamed.getOrDefault(fnAddr, Map.of()).containsValue(same.getName())) {
                throw new ApiError("VARIABLE_CHANGED", "Variable '" + requested + "' in " + fn.getName()
                        + " was split, merged or removed by an earlier edit. Send that edit first, "
                        + "decompile again, then edit this variable", null);
            }
            name = same.getName();
        }
        for (Variable v : fn.getAllVariables()) {
            if (v.getName().equals(name)) return new DbVarHandle(v);
        }
        // A decompiler name the caller never saw (it appeared mid-batch) must not match.
        boolean liveNameAllowed = seen == null || renamed != null || identity != null;
        if (liveNameAllowed) {
            for (HighSymbol hs : localSymbols(fn)) {
                if (hs.getName().equals(name)) return new HighVarHandle(fn, hs);
            }
        }
        List<String> available = seen != null
                ? List.copyOf(seen.keySet())
                : localSymbols(fn).stream().map(HighSymbol::getName).toList();
        throw new ApiError("VARIABLE_NOT_FOUND", "Variable '" + requested + "' not found in " + fn.getName()
                + (available.isEmpty() ? ", which has no variables" : ". Its variables are: "
                        + String.join(", ", available)), null, Map.of("available_variables", available));
    }

    private GlobalHandle resolveGlobal(String target) {
        Program p = ws.program();
        Address addr = ws.parseAddress(target);
        if (addr != null) {
            Symbol sym = p.getSymbolTable().getPrimarySymbol(addr);
            if (sym != null && sym.isGlobal()) return new GlobalHandle(sym, addr);
        }
        List<Symbol> found = p.getSymbolTable().getGlobalSymbols(target);
        if (found.size() == 1) return new GlobalHandle(found.getFirst(), found.getFirst().getAddress());
        if (found.size() > 1) {
            throw new ApiError("AMBIGUOUS_TARGET", "Multiple globals named " + target + "; pass address", null);
        }
        throw new ApiError("GLOBAL_NOT_FOUND", "Global symbol not found: " + target, null);
    }

    private DataType parseType(String typeSpec) throws Exception {
        String trimmed = typeSpec.trim();
        DataTypeManager dtm = ws.program().getDataTypeManager();
        DataType direct = dtm.getDataType(trimmed);
        if (direct != null) return direct;

        DataTypeParser parser = new DataTypeParser(dtm, dtm, null, DataTypeParser.AllowedDataTypes.ALL);
        try {
            if (trimmed.startsWith("/")) {
                int modIdx = firstPtrOrArrayIndex(trimmed);
                String prefix = modIdx >= 0 ? trimmed.substring(0, modIdx) : trimmed;
                int slash = prefix.lastIndexOf('/');
                if (slash >= 0) {
                    String catText = slash == 0 ? "/" : prefix.substring(0, slash);
                    String rest = trimmed.substring(slash + 1).trim();
                    return parser.parse(rest, new CategoryPath(catText));
                }
            }
            return parser.parse(trimmed);
        } catch (InvalidDataTypeException ex) {
            String baseName = extractBaseTypeName(trimmed);
            if (!baseName.isEmpty()) {
                List<DataType> matches = new ArrayList<>();
                dtm.findDataTypes(baseName, matches);
                DataType preferred = trimmed.equals(baseName) ? TypeNames.preferred(dtm, baseName) : null;
                if (preferred != null) return preferred;
                if (matches.size() > 1) {
                    List<String> paths = matches.stream().limit(5).map(DataType::getPathName).toList();
                    throw new ApiError("AMBIGUOUS_TYPE",
                            "Ambiguous data type '" + typeSpec + "'; specify full path: " + paths, null);
                }
            }
            String message = ex.getMessage() == null ? "Invalid data type: " + typeSpec : ex.getMessage();
            throw new ApiError("INVALID_TYPE", message + functionPointerHint(typeSpec), null);
        }
    }

    private static String functionPointerHint(String spec) {
        return FUNCTION_POINTER_PATTERN.matcher(spec).find()
                ? ". Inline function-pointer types are not supported: declare one with define_type, "
                        + "e.g. 'typedef int (*main_fn)(int, char **);', then use the name main_fn"
                : "";
    }

    private static int firstPtrOrArrayIndex(String s) {
        for (int i = 0; i < s.length(); i++) {
            char ch = s.charAt(i);
            if (ch == '*' || ch == '[') return i;
        }
        return -1;
    }

    private static int firstModifierIndex(String s) {
        for (int i = 0; i < s.length(); i++) {
            char ch = s.charAt(i);
            if (ch == '*' || ch == '[' || Character.isWhitespace(ch)) return i;
        }
        return -1;
    }

    private static String extractBaseTypeName(String spec) {
        int mod = firstModifierIndex(spec);
        String base = mod >= 0 ? spec.substring(0, mod) : spec;
        int slash = base.lastIndexOf('/');
        return slash >= 0 ? base.substring(slash + 1).trim() : base.trim();
    }

    private static List<CapturedData> captureDataUnitsInRange(Program p, Address start, Address end) {
        List<CapturedData> list = new ArrayList<>();
        DataIterator it = p.getListing().getDefinedData(new AddressSet(start, end), true);
        while (it.hasNext()) {
            Data d = it.next();
            list.add(new CapturedData(
                    d.getAddress().toString(),
                    d.getDataType().getPathName(),
                    d.getLength(),
                    commentsToStringMap(captureComments(d)),
                    isVolatile(d)));
        }
        return list;
    }

    private static Map<CommentType, String> captureComments(Data data) {
        Map<CommentType, String> map = new EnumMap<>(CommentType.class);
        for (CommentType ct : CommentType.values()) {
            String c = data.getComment(ct);
            if (c != null) map.put(ct, c);
        }
        return map;
    }

    private static Map<String, String> commentsToStringMap(Map<CommentType, String> comments) {
        if (comments.isEmpty()) return Map.of();
        Map<String, String> out = new LinkedHashMap<>();
        for (Map.Entry<CommentType, String> e : comments.entrySet()) {
            out.put(e.getKey().name(), e.getValue());
        }
        return out;
    }

    private static void applyCommentsToData(Data data, Map<CommentType, String> captured, Object opCommentsObj) {
        for (Map.Entry<CommentType, String> ce : captured.entrySet()) {
            data.setComment(ce.getKey(), ce.getValue());
        }
        if (opCommentsObj instanceof Map<?, ?> rawMap) {
            for (Map.Entry<?, ?> entry : rawMap.entrySet()) {
                if (entry.getKey() == null || entry.getValue() == null) continue;
                try {
                    CommentType ct = CommentType.valueOf(String.valueOf(entry.getKey()));
                    data.setComment(ct, String.valueOf(entry.getValue()));
                } catch (IllegalArgumentException ignored) {
                }
            }
        }
    }

    private static void requireWrite(ApiError.AccessMode mode) {
        if (mode != ApiError.AccessMode.READ_WRITE) {
            throw new ApiError("READ_ONLY", "Write operations are forbidden on read-only endpoints", null);
        }
    }

    private record GlobalHandle(Symbol symbol, Address address) {}

    private record CapturedData(String address, String typePath, int length, Map<String, String> comments, boolean isVolatile) {
        Map<String, Object> toRestoreOp(String fnHint) {
            Map<String, Object> m = new LinkedHashMap<>();
            m.put("op", "set_global_type");
            m.put("target", address);
            m.put("type", typePath);
            if (length > 0) m.put("length", length);
            m.put("allow_resize", true);
            if (isVolatile) m.put("volatile", true);
            if (!comments.isEmpty()) m.put("comments", comments);
            if (fnHint != null) m.put("function", fnHint);
            return m;
        }
    }

    private static final class PreResolution {
        final Map<String, Function> touchedFunctions = new LinkedHashMap<>();
        final Map<String, Function> fnAliases = new HashMap<>();
        final Set<String> pendingCreatedAddrs = new LinkedHashSet<>();
        final Map<String, String> pendingCreatedNames = new HashMap<>();
        final Map<String, Address> globalAliases = new HashMap<>();
        final Set<Address> propagationCandidateAddrs = new LinkedHashSet<>();
    }

    /**
     * What makes a decompiler variable the same one after a re-decompile: its parameter slot, or the
     * instructions that compute it, with storage to break ties and for variables no instruction computes.
     */
    private record VarIdentity(int parameter, Set<Address> definitions, Address storage, Address firstUse) {
        static VarIdentity of(HighSymbol hs) {
            if (hs.isParameter()) return new VarIdentity(hs.getCategoryIndex(), Set.of(), null, null);
            Set<Address> definitions = new HashSet<>();
            var variable = hs.getHighVariable();
            if (variable != null) {
                for (var instance : variable.getInstances()) {
                    PcodeOp def = instance.getDef();
                    // Merge and side-effect markers sit on addresses that many variables share.
                    if (def != null && def.getOpcode() != PcodeOp.MULTIEQUAL && def.getOpcode() != PcodeOp.INDIRECT) {
                        definitions.add(def.getSeqnum().getTarget());
                    }
                }
            }
            var storage = hs.getStorage();
            var first = storage == null ? null : storage.getFirstVarnode();
            return new VarIdentity(-1, definitions, first == null ? null : first.getAddress(), hs.getPCAddress());
        }

        /** The one symbol that is still this variable, or null when that is no longer certain. */
        HighSymbol findIn(List<HighSymbol> symbols) {
            List<HighSymbol> matches = symbols.stream().filter(hs -> {
                VarIdentity other = of(hs);
                if (parameter >= 0 || other.parameter >= 0) return parameter == other.parameter;
                if (!definitions.isEmpty()) return !Collections.disjoint(definitions, other.definitions);
                return Objects.equals(storage, other.storage) && Objects.equals(firstUse, other.firstUse);
            }).toList();
            if (matches.size() > 1) {
                matches = matches.stream().filter(hs -> Objects.equals(storage, of(hs).storage)).toList();
            }
            return matches.size() == 1 ? matches.getFirst() : null;
        }
    }

    private static final class BatchVars {
        /** Off during revert, which only restores names that were valid before. */
        boolean checkNames;
        /** Function address to variable names before the batch; a null identity is a database-only variable. */
        final Map<String, Map<String, VarIdentity>> before = new HashMap<>();
        /** Function address to name used by the caller to the variable's current name. */
        final Map<String, Map<String, String>> renamed = new HashMap<>();
        /** Function address to parameter names set by a signature edit in this batch. */
        final Map<String, Set<String>> declared = new HashMap<>();
    }

    private interface VarHandle {
        String name();
        String dataTypePath();
        String comment();
        /** True for a decompiler local that the program database does not hold yet. */
        boolean unstored();
        /** Stack offset of the variable's first byte, or null when it is not on the stack. */
        Integer stackOffset();
        void rename(String newName) throws Exception;
        void setType(DataType dt) throws Exception;
        void setComment(String text) throws Exception;
    }

    private record DbVarHandle(Variable v) implements VarHandle {
        @Override public String name() { return v.getName(); }
        @Override public String dataTypePath() { return v.getDataType().getPathName(); }
        @Override public String comment() { return v.getComment(); }
        @Override public boolean unstored() { return false; }
        @Override public Integer stackOffset() { return v.isStackVariable() ? v.getStackOffset() : null; }
        @Override public void rename(String newName) throws Exception { v.setName(newName, SourceType.USER_DEFINED); }
        @Override public void setType(DataType dt) throws Exception { v.setDataType(dt, SourceType.USER_DEFINED); }
        @Override public void setComment(String text) { v.setComment(text); }
    }

    private static final class HighVarHandle implements VarHandle {
        private final Function fn;
        private final HighSymbol hs;

        HighVarHandle(Function fn, HighSymbol hs) {
            this.fn = fn;
            this.hs = hs;
        }

        @Override public String name() { return hs.getName(); }
        @Override public String dataTypePath() { return hs.getDataType().getPathName(); }

        @Override
        public boolean unstored() {
            return !hs.isParameter() && HighFunctionDBUtil.getFunctionVariable(hs) == null;
        }

        @Override
        public Integer stackOffset() {
            var storage = hs.getStorage();
            return storage != null && storage.isStackStorage() ? storage.getStackOffset() : null;
        }

        @Override
        public String comment() {
            Variable v = HighFunctionDBUtil.getFunctionVariable(hs);
            return v == null ? null : v.getComment();
        }

        @Override
        public void rename(String newName) throws Exception {
            HighFunctionDBUtil.updateDBVariable(hs, newName, null, SourceType.USER_DEFINED);
        }

        @Override
        public void setType(DataType dt) throws Exception {
            HighFunctionDBUtil.updateDBVariable(hs, null, dt, SourceType.USER_DEFINED);
        }

        @Override
        public void setComment(String text) throws Exception {
            Variable v = HighFunctionDBUtil.getFunctionVariable(hs);
            if (v == null) {
                HighFunctionDBUtil.updateDBVariable(hs, hs.getName(), hs.getDataType(), SourceType.USER_DEFINED);
                for (Variable cand : fn.getAllVariables()) {
                    if (cand.getName().equals(hs.getName())) { v = cand; break; }
                }
            }
            if (v == null) throw new ApiError("VARIABLE_NOT_FOUND", "Could not materialize DB variable for " + hs.getName(), null);
            v.setComment(text);
        }
    }
}

package org.esperware.ghidramcp;

import com.google.gson.Gson;
import ghidra.app.decompiler.ClangLine;
import ghidra.app.decompiler.ClangToken;
import ghidra.app.decompiler.ClangTokenGroup;
import ghidra.app.decompiler.component.DecompilerUtils;
import ghidra.program.model.address.Address;
import ghidra.program.model.block.BasicBlockModel;
import ghidra.program.model.block.CodeBlock;
import ghidra.program.model.block.CodeBlockIterator;
import ghidra.program.model.block.CodeBlockReference;
import ghidra.program.model.data.Array;
import ghidra.program.model.data.BuiltInDataTypeManager;
import ghidra.program.model.data.Composite;
import ghidra.program.model.data.DataType;
import ghidra.program.model.data.DataTypeComponent;
import ghidra.program.model.data.Pointer;
import ghidra.program.model.data.Structure;
import ghidra.program.model.data.TypeDef;
import ghidra.program.model.data.Union;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.Bookmark;
import ghidra.program.model.listing.CommentType;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.listing.Parameter;
import ghidra.program.model.listing.Program;
import ghidra.program.model.listing.StackFrame;
import ghidra.program.model.listing.Variable;
import ghidra.program.model.mem.MemoryAccessException;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.pcode.HighFunction;
import ghidra.program.model.pcode.HighSymbol;
import ghidra.program.model.pcode.HighVariable;
import ghidra.program.model.pcode.PcodeOp;
import ghidra.program.model.pcode.PcodeOpAST;
import ghidra.program.model.pcode.SequenceNumber;
import ghidra.program.model.pcode.Varnode;
import ghidra.program.model.symbol.Equate;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.Symbol;
import ghidra.program.model.symbol.SymbolIterator;
import ghidra.program.model.symbol.SymbolType;
import ghidra.program.util.DefinedStringIterator;
import ghidra.util.task.TaskMonitor;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.HexFormat;
import java.util.Iterator;
import java.util.LinkedHashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.TreeSet;
import java.util.concurrent.TimeUnit;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** Thread-safe read-only query service backing all 13 read MCP tools and WebUI inspection endpoints. */
final class InspectService {
    private static final int DECOMPILE_TIMEOUT_SEC = ProgramAnalyzer.DECOMPILE_TIMEOUT_SEC;
    private static final int SEARCH_DECOMPILE_TIMEOUT_SEC = 2;
    private static final long PSEUDOCODE_SEARCH_BUDGET_NANOS = TimeUnit.SECONDS.toNanos(3);
    private static final long ISSUE_SCAN_BUDGET_NANOS = TimeUnit.SECONDS.toNanos(4);
    private static final int PSEUDOCODE_SLICE_CHARS = 24_000;
    private static final int MAX_LIST_LIMIT = 200;
    private static final int MAX_MEMORY_BYTES = 4096;
    private static final int TYPE_COMPONENTS_CAP = 100;
    private static final int MAX_PCODE_OPS = 500;
    private static final int MAX_CFG_BLOCKS = 500;
    private static final Pattern WARNING_COMMENT_PATTERN = Pattern.compile("/\\*\\s*WARNING:\\s*(.*?)\\s*\\*/", Pattern.DOTALL);

    private final ProgramWorkspace ws;
    private final VersionStore store;
    private final Gson gson = new Gson();

    private record OffsetCursor(int offset) {}

    private record SearchCursor(String query, String scope, String nextAddress, int offset) {}

    InspectService(ProgramWorkspace ws, VersionStore store) {
        this.ws = ws;
        this.store = store;
    }

    Map<String, Object> programInfo() throws Exception {
        return ws.withReadLock(() -> {
            Map<String, Object> out = new LinkedHashMap<>();
            out.put("ok", true);
            out.putAll(collectProgramMetadata(store.currentVersion()));
            return out;
        });
    }

    Map<String, Object> collectProgramMetadata(long version) {
        Program p = ws.program();
        List<Map<String, Object>> segments = new ArrayList<>();
        for (MemoryBlock block : p.getMemory().getBlocks()) {
            Map<String, Object> seg = new LinkedHashMap<>();
            seg.put("name", block.getName());
            seg.put("start", block.getStart().toString());
            seg.put("end", block.getEnd().toString());
            seg.put("size", block.getSize());
            seg.put("read", block.isRead());
            seg.put("write", block.isWrite());
            seg.put("execute", block.isExecute());
            seg.put("initialized", block.isInitialized());
            seg.put("overlay", block.isOverlay());
            seg.put("external", block.isExternalBlock());
            segments.add(seg);
        }
        List<String> entryPoints = new ArrayList<>();
        var entries = p.getSymbolTable().getExternalEntryPointIterator();
        while (entries.hasNext() && entryPoints.size() < 32) {
            Address addr = entries.next();
            Function fn = p.getFunctionManager().getFunctionAt(addr);
            MemoryBlock block = p.getMemory().getBlock(addr);
            if (fn != null && !isExternalFunction(p, fn) && (block == null || block.isExecute())) {
                entryPoints.add(addr.toString());
            }
        }
        int fnCount = 0;
        FunctionIterator fnIt = p.getFunctionManager().getFunctions(true);
        while (fnIt.hasNext()) {
            fnIt.next();
            fnCount++;
        }
        Map<String, Object> out = new LinkedHashMap<>();
        out.put("version", version);
        out.put("binary_name", ws.binaryName());
        out.put("binary_sha256", ws.binarySha256());
        out.put("ghidra_version", ws.ghidraVersion());
        out.put("analysis_version", ws.analysisVersion());
        out.put("format", p.getExecutableFormat());
        out.put("language", p.getLanguageID().getIdAsString());
        out.put("compiler", p.getCompilerSpec().getCompilerSpecID().getIdAsString());
        out.put("endian", p.getMemory().isBigEndian() ? "big" : "little");
        out.put("function_count", fnCount);
        out.put("type_count", p.getDataTypeManager().getDataTypeCount(false));
        out.put("entry_points", entryPoints);
        out.put("segments", segments);
        return out;
    }

    static boolean isExternalFunction(Program p, Function fn) {
        if (fn == null) return false;
        if (fn.isExternal()) return true;
        MemoryBlock block = p.getMemory().getBlock(fn.getEntryPoint());
        return block != null && block.isExternalBlock();
    }

    Map<String, Object> listFunctions(Map<String, Object> args) throws Exception {
        String filter = ApiError.optStr(args, "filter");
        String sort = ApiError.optStr(args, "sort");
        if (sort != null && !List.of("address", "name", "size").contains(sort)) {
            throw new ApiError("INVALID_ARGUMENT", "sort must be address, name, or size", null);
        }
        int limit = ApiError.optInt(args, "limit", 50, 1, MAX_LIST_LIMIT);
        OffsetCursor cursor = ApiError.decodeCursor(gson, args == null ? null : args.get("cursor"), OffsetCursor.class);
        int start = cursor == null ? 0 : Math.max(0, cursor.offset());
        String folded = filter == null ? null : filter.toLowerCase(Locale.ROOT);

        return ws.withReadLock(() -> {
            List<Function> all = new ArrayList<>();
            FunctionIterator it = ws.program().getFunctionManager().getFunctions(true);
            while (it.hasNext()) {
                Function fn = it.next();
                if (folded != null) {
                    String name = fn.getName().toLowerCase(Locale.ROOT);
                    String addr = fn.getEntryPoint().toString().toLowerCase(Locale.ROOT);
                    if (!name.contains(folded) && !addr.contains(folded)) continue;
                }
                all.add(fn);
            }
            if ("name".equals(sort)) {
                all.sort(Comparator.comparing(Function::getName, String.CASE_INSENSITIVE_ORDER));
            } else if ("size".equals(sort)) {
                all.sort((a, b) -> Long.compare(b.getBody().getNumAddresses(), a.getBody().getNumAddresses()));
            }
            int pageStart = Math.min(start, all.size());
            int end = pageStart + Math.min(limit, all.size() - pageStart);
            List<Map<String, Object>> page = new ArrayList<>(end - pageStart);
            for (int i = pageStart; i < end; i++) {
                Function fn = all.get(i);
                Map<String, Object> row = new LinkedHashMap<>();
                row.put("address", fn.getEntryPoint().toString());
                row.put("name", fn.getName());
                row.put("size", fn.getBody().getNumAddresses());
                row.put("external", isExternalFunction(ws.program(), fn));
                row.put("signature", fn.getPrototypeString(false, true));
                page.add(row);
            }
            Map<String, Object> out = new LinkedHashMap<>();
            out.put("ok", true);
            out.put("version", store.currentVersion());
            out.put("total", all.size());
            out.put("functions", page);
            if (end < all.size()) out.put("next_cursor", ApiError.encodeCursor(gson, new OffsetCursor(end)));
            return out;
        });
    }

    Map<String, Object> listSymbols(Map<String, Object> args) throws Exception {
        String kind = ApiError.reqStr(args, "kind");
        if (!List.of("imports", "exports", "globals", "strings", "classes", "namespaces").contains(kind)) {
            throw new ApiError("INVALID_ARGUMENT",
                    "kind must be imports, exports, globals, strings, classes, or namespaces", null);
        }
        String filter = ApiError.optStr(args, "filter");
        String folded = filter == null ? null : filter.toLowerCase(Locale.ROOT);
        int limit = ApiError.optInt(args, "limit", 50, 1, MAX_LIST_LIMIT);
        OffsetCursor cursor = ApiError.decodeCursor(gson, args == null ? null : args.get("cursor"), OffsetCursor.class);
        int start = cursor == null ? 0 : Math.max(0, cursor.offset());

        return ws.withReadLock(() -> {
            List<Map<String, Object>> items = collectSymbols(kind, folded);
            int pageStart = Math.min(start, items.size());
            int end = pageStart + Math.min(limit, items.size() - pageStart);
            Map<String, Object> out = new LinkedHashMap<>();
            out.put("ok", true);
            out.put("version", store.currentVersion());
            out.put("kind", kind);
            out.put("total", items.size());
            out.put("items", items.subList(pageStart, end));
            if (end < items.size()) out.put("next_cursor", ApiError.encodeCursor(gson, new OffsetCursor(end)));
            return out;
        });
    }

    List<Map<String, Object>> collectSymbols(String kind, String folded) {
        Program p = ws.program();
        List<Map<String, Object>> items = new ArrayList<>();
        switch (kind) {
            case "imports" -> addSymbolRows(p.getSymbolTable().getExternalSymbols(), folded, items);
            case "exports" -> {
                SymbolIterator it = p.getSymbolTable().getAllSymbols(true);
                while (it.hasNext()) {
                    Symbol s = it.next();
                    if (!s.isExternalEntryPoint()) continue;
                    if (matches(s.getName(), s.getAddress().toString(), folded)) items.add(symbolRow(s));
                }
            }
            case "globals" -> {
                SymbolIterator it = p.getSymbolTable().getSymbolIterator(true);
                while (it.hasNext()) {
                    Symbol s = it.next();
                    if (!s.isGlobal() || !s.isPrimary() || s.isExternal() || s.getSymbolType() == SymbolType.FUNCTION) {
                        continue;
                    }
                    if (!matches(s.getName(), s.getAddress().toString(), folded)) continue;
                    Map<String, Object> row = symbolRow(s);
                    Data d = p.getListing().getDefinedDataAt(s.getAddress());
                    if (d != null) {
                        row.put("data_type", d.getDataType().getDisplayName());
                        row.put("size", d.getLength());
                    }
                    items.add(row);
                }
            }
            case "strings" -> {
                DefinedStringIterator it = DefinedStringIterator.forProgram(p);
                while (it.hasNext()) {
                    Data d = it.next();
                    String val = d.getDefaultValueRepresentation();
                    String addr = d.getAddress().toString();
                    if (!matches(val, addr, folded)) continue;
                    Map<String, Object> row = new LinkedHashMap<>();
                    row.put("address", addr);
                    row.put("value", val);
                    row.put("length", d.getLength());
                    row.put("data_type", d.getDataType().getDisplayName());
                    items.add(row);
                }
            }
            case "classes" -> {
                var it = p.getSymbolTable().getClassNamespaces();
                while (it.hasNext()) {
                    var cls = it.next();
                    String name = cls.getName(true);
                    if (folded != null && !name.toLowerCase(Locale.ROOT).contains(folded)) continue;
                    items.add(Map.of("name", cls.getName(), "full_name", name, "id", cls.getID()));
                }
            }
            case "namespaces" -> {
                SymbolIterator it = p.getSymbolTable().getSymbolIterator(true);
                while (it.hasNext()) {
                    Symbol s = it.next();
                    if (s.getSymbolType() != SymbolType.NAMESPACE) continue;
                    String full = s.getName(true);
                    if (folded != null && !full.toLowerCase(Locale.ROOT).contains(folded)) continue;
                    items.add(Map.of("name", s.getName(), "full_name", full, "id", s.getID()));
                }
            }
            default -> throw new ApiError("INVALID_ARGUMENT", "Unsupported kind: " + kind, null);
        }
        return items;
    }

    private static void addSymbolRows(SymbolIterator it, String folded, List<Map<String, Object>> out) {
        while (it.hasNext()) {
            Symbol s = it.next();
            if (matches(s.getName(true), s.getAddress().toString(), folded)) out.add(symbolRow(s));
        }
    }

    private static Map<String, Object> symbolRow(Symbol s) {
        Map<String, Object> row = new LinkedHashMap<>();
        row.put("name", s.getName());
        row.put("full_name", s.getName(true));
        row.put("address", s.getAddress().toString());
        row.put("type", s.getSymbolType().toString());
        row.put("source", s.getSource().toString());
        return row;
    }

    private static boolean matches(String text, String addr, String folded) {
        if (folded == null) return true;
        return (text != null && text.toLowerCase(Locale.ROOT).contains(folded))
                || (addr != null && addr.toLowerCase(Locale.ROOT).contains(folded));
    }

    Map<String, Object> decompile(Map<String, Object> args) throws Exception {
        String target = ApiError.reqStr(args, "target");
        boolean includeVars = ApiError.optBool(args, "include_vars", true);
        int offset = ApiError.optInt(args, "offset", 0, 0, Integer.MAX_VALUE);
        boolean includeWarnings = ApiError.optBool(args, "include_warnings", false);
        boolean includeLineMap = ApiError.optBool(args, "include_line_map", false);
        String includePcode = ApiError.optStr(args, "include_pcode");
        if (includePcode == null) includePcode = "none";
        if (!List.of("none", "high", "raw").contains(includePcode)) {
            throw new ApiError("INVALID_ARGUMENT", "include_pcode must be none, high, or raw", null);
        }
        String style = ApiError.optStr(args, "simplification_style");
        if (style == null) style = "decompile";
        if (!List.of("decompile", "firstpass", "normalize").contains(style)) {
            throw new ApiError("INVALID_ARGUMENT", "simplification_style must be decompile, firstpass, or normalize", null);
        }
        final String pcodeMode = includePcode;
        final String simpStyle = style;

        return ws.withReadLock(() -> {
            Program p = ws.program();
            Function fn = ws.resolveFunction(target);
            boolean needDetailed = !"decompile".equals(simpStyle) || includeLineMap || "high".equals(pcodeMode);

            String status;
            String rawCode;
            String error;
            List<Map<String, Object>> variables;
            List<Map<String, Object>> globals;
            HighFunction highFunction = null;
            ClangTokenGroup markup = null;

            if (needDetailed) {
                ProgramWorkspace.DetailedDecompile det = ws.decompileDetailed(fn, DECOMPILE_TIMEOUT_SEC, simpStyle);
                status = det.status();
                rawCode = det.code();
                error = det.error();
                variables = det.variables();
                globals = det.globals();
                highFunction = det.highFunction();
                markup = det.markup();
            } else {
                ProgramWorkspace.CachedDecompile cached = ws.decompileCached(fn, DECOMPILE_TIMEOUT_SEC);
                status = cached.status();
                rawCode = cached.code();
                error = cached.error();
                variables = cached.variables();
                globals = cached.globals();
            }

            String fullCode = rawCode == null ? "" : rawCode;
            if (offset > 0 && offset >= fullCode.length()) {
                throw new ApiError("INVALID_ARGUMENT", "offset " + offset + " is past the end of the pseudocode ("
                        + fullCode.length() + " characters). Use next_offset from the previous call, or 0", null);
            }
            int start = Math.min(offset, fullCode.length());
            int end = Math.min(start + PSEUDOCODE_SLICE_CHARS, fullCode.length());
            boolean truncated = end < fullCode.length();

            Map<String, Object> out = new LinkedHashMap<>();
            out.put("ok", true);
            out.put("version", store.currentVersion());
            out.put("function", Map.of(
                    "address", fn.getEntryPoint().toString(),
                    "name", fn.getName(),
                    "signature", fn.getPrototypeString(false, true),
                    "comment", fn.getComment() == null ? "" : fn.getComment()));
            out.put("decompile_status", status);
            if (!"decompile".equals(simpStyle)) out.put("simplification_style", simpStyle);
            if (error != null) out.put("decompile_error", error);
            out.put("pseudocode", fullCode.substring(start, end));
            out.put("truncated", truncated);
            if (truncated) out.put("next_offset", end);
            if (includeVars) {
                out.put("variables", variables);
                out.put("globals", globals);
            }
            if (includeWarnings) {
                out.put("warnings", extractDecompileWarnings(p, fn, status, fullCode));
            }
            if (includeLineMap && markup != null) {
                out.put("line_map", buildLineMap(markup));
            }
            if ("high".equals(pcodeMode) && highFunction != null) {
                boolean[] pcodeTruncated = {false};
                out.put("pcode", extractHighPcode(p, highFunction, pcodeTruncated));
                out.put("pcode_truncated", pcodeTruncated[0]);
            } else if ("raw".equals(pcodeMode)) {
                boolean[] pcodeTruncated = {false};
                out.put("pcode", extractRawPcode(p, fn, pcodeTruncated));
                out.put("pcode_truncated", pcodeTruncated[0]);
            }
            return out;
        });
    }

    Map<String, Object> getCfg(Map<String, Object> args) throws Exception {
        String target = ApiError.reqStr(args, "target");
        boolean includeInstructions = ApiError.optBool(args, "include_instructions", false);

        return ws.withReadLock(() -> {
            Program p = ws.program();
            Function fn = ws.resolveFunction(target);
            Map<String, Object> fnMeta = new LinkedHashMap<>();
            fnMeta.put("address", fn.getEntryPoint().toString());
            fnMeta.put("name", fn.getName());
            fnMeta.put("signature", fn.getPrototypeString(false, true));
            fnMeta.put("is_noreturn", fn.hasNoReturn());
            fnMeta.put("is_inline", fn.isInline());
            fnMeta.put("is_thunk", fn.isThunk());
            fnMeta.put("call_fixup", fn.getCallFixup() == null ? "" : fn.getCallFixup());
            fnMeta.put("custom_storage", fn.hasCustomVariableStorage());

            BasicBlockModel bbm = new BasicBlockModel(p);
            CodeBlockIterator cbi = bbm.getCodeBlocksContaining(fn.getBody(), TaskMonitor.DUMMY);
            List<Map<String, Object>> blocks = new ArrayList<>();
            while (cbi.hasNext() && blocks.size() < MAX_CFG_BLOCKS) {
                CodeBlock cb = cbi.next();
                Map<String, Object> row = new LinkedHashMap<>();
                row.put("start", cb.getFirstStartAddress().toString());
                row.put("min_address", cb.getMinAddress().toString());
                row.put("max_address", cb.getMaxAddress().toString());
                row.put("size", cb.getNumAddresses());
                row.put("flow_type", cb.getFlowType().toString());

                int instrCount = 0;
                List<Map<String, Object>> instrRows = includeInstructions ? new ArrayList<>() : null;
                InstructionIterator insIt = p.getListing().getInstructions(cb, true);
                while (insIt.hasNext()) {
                    Instruction ins = insIt.next();
                    instrCount++;
                    if (instrRows != null && instrRows.size() < 200) {
                        String mn = ins.getMnemonicString();
                        String full = ins.toString();
                        String operands = full.length() > mn.length() ? full.substring(mn.length()).trim() : "";
                        instrRows.add(Map.of(
                                "address", ins.getAddress().toString(),
                                "mnemonic", mn,
                                "operands", operands));
                    }
                }
                row.put("instruction_count", instrCount);
                if (instrRows != null) row.put("instructions", instrRows);

                List<Map<String, Object>> succs = new ArrayList<>();
                var destIt = cb.getDestinations(TaskMonitor.DUMMY);
                while (destIt.hasNext()) {
                    CodeBlockReference ref = destIt.next();
                    Map<String, Object> edge = new LinkedHashMap<>();
                    CodeBlock destBlk = ref.getDestinationBlock();
                    edge.put("target_block", destBlk != null
                            ? destBlk.getFirstStartAddress().toString()
                            : ref.getDestinationAddress().toString());
                    edge.put("target_address", ref.getDestinationAddress().toString());
                    edge.put("from_address", ref.getSourceAddress().toString());
                    edge.put("flow_type", ref.getFlowType().toString());
                    succs.add(edge);
                }
                row.put("successors", succs);

                List<Map<String, Object>> preds = new ArrayList<>();
                var srcIt = cb.getSources(TaskMonitor.DUMMY);
                while (srcIt.hasNext()) {
                    CodeBlockReference ref = srcIt.next();
                    Map<String, Object> edge = new LinkedHashMap<>();
                    CodeBlock srcBlk = ref.getSourceBlock();
                    edge.put("source_block", srcBlk != null
                            ? srcBlk.getFirstStartAddress().toString()
                            : ref.getSourceAddress().toString());
                    edge.put("source_address", ref.getSourceAddress().toString());
                    edge.put("to_address", ref.getDestinationAddress().toString());
                    edge.put("flow_type", ref.getFlowType().toString());
                    preds.add(edge);
                }
                row.put("predecessors", preds);
                blocks.add(row);
            }
            boolean truncated = cbi.hasNext();

            StackFrame sf = fn.getStackFrame();
            Map<String, Object> frameInfo = new LinkedHashMap<>();
            frameInfo.put("frame_size", sf.getFrameSize());
            frameInfo.put("local_size", sf.getLocalSize());
            frameInfo.put("parameter_size", sf.getParameterSize());
            frameInfo.put("parameter_offset", sf.getParameterOffset());
            frameInfo.put("return_address_offset", sf.getReturnAddressOffset());
            frameInfo.put("grows_negative", sf.growsNegative());
            List<Map<String, Object>> stackVars = new ArrayList<>();
            for (Variable v : sf.getStackVariables()) {
                Map<String, Object> sv = new LinkedHashMap<>();
                sv.put("name", v.getName());
                sv.put("offset", v.getStackOffset());
                sv.put("size", v.getLength());
                sv.put("data_type", v.getDataType().getDisplayName());
                sv.put("is_parameter", v instanceof Parameter);
                stackVars.add(sv);
            }
            frameInfo.put("stack_variables", stackVars);

            Map<String, Object> out = new LinkedHashMap<>();
            out.put("ok", true);
            out.put("version", store.currentVersion());
            out.put("function", fnMeta);
            out.put("block_count", blocks.size());
            out.put("blocks_truncated", truncated);
            out.put("blocks", blocks);
            out.put("stack_frame", frameInfo);
            return out;
        });
    }

    Map<String, Object> listIssues(Map<String, Object> args) throws Exception {
        String kind = ApiError.optStr(args, "kind");
        if (kind == null) kind = "all";
        if (!List.of("bookmarks", "decompile", "all").contains(kind)) {
            throw new ApiError("INVALID_ARGUMENT", "kind must be bookmarks, decompile, or all", null);
        }
        String category = ApiError.optStr(args, "category");
        String foldedCategory = category == null ? null : category.toLowerCase(Locale.ROOT);
        int limit = ApiError.optInt(args, "limit", 50, 1, MAX_LIST_LIMIT);
        OffsetCursor cursor = ApiError.decodeCursor(gson, args == null ? null : args.get("cursor"), OffsetCursor.class);
        int start = cursor == null ? 0 : Math.max(0, cursor.offset());
        final String finalKind = kind;

        return ws.withReadLock(() -> {
            Program p = ws.program();
            List<Map<String, Object>> issues = new ArrayList<>();

            if ("bookmarks".equals(finalKind) || "all".equals(finalKind)) {
                Iterator<Bookmark> it = p.getBookmarkManager().getBookmarksIterator();
                while (it.hasNext()) {
                    Bookmark b = it.next();
                    String type = b.getTypeString() == null ? "" : b.getTypeString();
                    String cat = b.getCategory() == null ? "" : b.getCategory();
                    if (foldedCategory != null
                            && !cat.toLowerCase(Locale.ROOT).contains(foldedCategory)
                            && !type.toLowerCase(Locale.ROOT).contains(foldedCategory)) {
                        continue;
                    }
                    Map<String, Object> row = new LinkedHashMap<>();
                    row.put("source", "bookmark");
                    row.put("type", type);
                    row.put("category", cat);
                    row.put("address", b.getAddress().toString());
                    row.put("comment", b.getComment() == null ? "" : b.getComment());
                    Function fn = p.getFunctionManager().getFunctionContaining(b.getAddress());
                    if (fn != null) {
                        row.put("function", fn.getName());
                        row.put("function_address", fn.getEntryPoint().toString());
                    }
                    issues.add(row);
                }
            }

            boolean decompileComplete = true;
            int scannedFunctions = 0;
            if ("decompile".equals(finalKind) || "all".equals(finalKind)) {
                long deadline = System.nanoTime() + ISSUE_SCAN_BUDGET_NANOS;
                FunctionIterator fnIt = p.getFunctionManager().getFunctions(true);
                while (fnIt.hasNext()) {
                    Function fn = fnIt.next();
                    if (isExternalFunction(p, fn)) continue;
                    if (System.nanoTime() >= deadline) {
                        decompileComplete = false;
                        break;
                    }
                    ProgramWorkspace.CachedDecompile res = ws.decompileCached(fn, SEARCH_DECOMPILE_TIMEOUT_SEC, deadline);
                    if (res == null) {
                        decompileComplete = false;
                        break;
                    }
                    scannedFunctions++;
                    List<String> warnings = extractDecompileWarnings(p, fn, res.status(), res.code());
                    if (warnings.isEmpty()) continue;
                    String issueCat = classifyIssueCategory(res.status(), warnings);
                    if (foldedCategory != null && !issueCat.toLowerCase(Locale.ROOT).contains(foldedCategory)) {
                        boolean anyMatch = false;
                        for (String w : warnings) {
                            if (w.toLowerCase(Locale.ROOT).contains(foldedCategory)) {
                                anyMatch = true;
                                break;
                            }
                        }
                        if (!anyMatch) continue;
                    }
                    Map<String, Object> row = new LinkedHashMap<>();
                    row.put("source", "decompile");
                    row.put("category", issueCat);
                    row.put("function", fn.getName());
                    row.put("function_address", fn.getEntryPoint().toString());
                    row.put("address", fn.getEntryPoint().toString());
                    row.put("decompile_status", res.status());
                    row.put("warnings", warnings);
                    issues.add(row);
                }
            }

            int pageStart = Math.min(start, issues.size());
            int end = pageStart + Math.min(limit, issues.size() - pageStart);
            Map<String, Object> out = new LinkedHashMap<>();
            out.put("ok", true);
            out.put("version", store.currentVersion());
            out.put("total", issues.size());
            out.put("decompile_scan_complete", decompileComplete);
            out.put("decompile_scanned_functions", scannedFunctions);
            out.put("issues", issues.subList(pageStart, end));
            if (end < issues.size()) out.put("next_cursor", ApiError.encodeCursor(gson, new OffsetCursor(end)));
            return out;
        });
    }

    Map<String, Object> sliceDataflow(Map<String, Object> args) throws Exception {
        String target = ApiError.reqStr(args, "target");
        String direction = ApiError.reqStr(args, "direction");
        if (!List.of("backward", "forward").contains(direction)) {
            throw new ApiError("INVALID_ARGUMENT", "direction must be backward or forward", null);
        }
        String varName = ApiError.optStr(args, "var_name");
        String addrSpec = ApiError.optStr(args, "address");
        if (varName == null && addrSpec == null) {
            throw new ApiError("INVALID_ARGUMENT", "At least one of var_name or address must be provided", null);
        }
        int maxOps = ApiError.optInt(args, "max_ops", 100, 1, 500);

        return ws.withReadLock(() -> {
            Program p = ws.program();
            Function fn = ws.resolveFunction(target);
            ProgramWorkspace.LiveDecompile live = ws.decompileFresh(fn, DECOMPILE_TIMEOUT_SEC);
            if (!"complete".equals(live.status()) || live.highFunction() == null) {
                throw new ApiError("EDIT_FAILED", "Could not decompile " + fn.getName() + " for slicing", null);
            }
            HighFunction hf = live.highFunction();

            HighSymbol targetSym = null;
            if (varName != null) {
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
                            "Variable '" + varName + "' not found in " + fn.getName(), null);
                }
            }

            Address seedAddr = null;
            if (addrSpec != null) {
                seedAddr = ws.parseAddress(addrSpec);
                if (seedAddr == null) {
                    throw new ApiError("INVALID_ARGUMENT", "Invalid address for slice_dataflow: " + addrSpec, null);
                }
            }

            List<Varnode> seeds = collectSliceSeeds(hf, targetSym, seedAddr, fn);
            if (seeds.isEmpty()) {
                throw new ApiError("NOT_FOUND", "No P-code seed found for the specified variable/address in " + fn.getName(), null);
            }

            Map<SequenceNumber, PcodeOp> slicedOps = new java.util.TreeMap<>();
            Set<Varnode> slicedVars = new LinkedHashSet<>();
            boolean backward = "backward".equals(direction);
            for (Varnode seed : seeds) {
                Set<PcodeOp> ops = backward
                        ? DecompilerUtils.getBackwardSliceToPCodeOps(seed)
                        : DecompilerUtils.getForwardSliceToPCodeOps(seed);
                if (ops != null) {
                    for (PcodeOp op : ops) {
                        if (op != null && op.getSeqnum() != null) {
                            slicedOps.putIfAbsent(op.getSeqnum(), op);
                        }
                    }
                }
                Set<Varnode> vns = backward
                        ? DecompilerUtils.getBackwardSlice(seed)
                        : DecompilerUtils.getForwardSlice(seed);
                if (vns != null) slicedVars.addAll(vns);
            }

            Set<String> involvedVars = new LinkedHashSet<>();
            for (Varnode vn : slicedVars) {
                HighVariable hv = vn.getHigh();
                if (hv != null && hv.getName() != null && !hv.getName().isBlank()) {
                    involvedVars.add(hv.getName());
                }
            }
            if (targetSym != null) involvedVars.add(targetSym.getName());

            TreeSet<Address> addrSet = new TreeSet<>();
            List<Map<String, Object>> opRows = new ArrayList<>();
            boolean truncated = false;
            for (PcodeOp op : slicedOps.values()) {
                if (op.getSeqnum() != null && op.getSeqnum().getTarget() != null) {
                    addrSet.add(op.getSeqnum().getTarget());
                }
                if (opRows.size() < maxOps) {
                    Address opAddr = op.getSeqnum() != null ? op.getSeqnum().getTarget() : null;
                    Instruction ins = opAddr == null ? null : p.getListing().getInstructionAt(opAddr);
                    opRows.add(formatPcodeOp(p, op, ins));
                } else {
                    truncated = true;
                }
            }

            Map<String, Object> seedInfo = new LinkedHashMap<>();
            if (targetSym != null) seedInfo.put("var_name", targetSym.getName());
            if (seedAddr != null) seedInfo.put("address", seedAddr.toString());

            Map<String, Object> out = new LinkedHashMap<>();
            out.put("ok", true);
            out.put("version", store.currentVersion());
            out.put("function", Map.of(
                    "address", fn.getEntryPoint().toString(),
                    "name", fn.getName()));
            out.put("direction", direction);
            out.put("seed", seedInfo);
            out.put("involved_variables", List.copyOf(involvedVars));
            out.put("addresses", addrSet.stream().map(Address::toString).toList());
            out.put("ops", opRows);
            out.put("truncated", truncated);
            return out;
        });
    }

    Map<String, Object> emulateSnippet(Map<String, Object> args) throws Exception {
        return EmulationService.emulateSnippet(ws, store, args);
    }

    private static List<Varnode> collectSliceSeeds(
            HighFunction hf, HighSymbol sym, Address addr, Function fn) {
        List<Varnode> seeds = new ArrayList<>();
        if (addr != null) {
            HighVariable symHv = sym == null ? null : sym.getHighVariable();
            Iterator<PcodeOpAST> opsAtAddr = hf.getPcodeOps(addr);
            while (opsAtAddr.hasNext()) {
                PcodeOpAST op = opsAtAddr.next();
                if (symHv != null) {
                    if (op.getOutput() != null && symHv.equals(op.getOutput().getHigh())) {
                        seeds.add(op.getOutput());
                    }
                    for (Varnode in : op.getInputs()) {
                        if (in != null && symHv.equals(in.getHigh())) {
                            seeds.add(in);
                        }
                    }
                } else {
                    if (op.getOutput() != null) seeds.add(op.getOutput());
                    for (Varnode in : op.getInputs()) {
                        if (in != null && !in.isConstant()) seeds.add(in);
                    }
                }
            }
        }
        if (seeds.isEmpty() && sym != null && sym.getHighVariable() != null) {
            HighVariable hv = sym.getHighVariable();
            if (hv.getRepresentative() != null) seeds.add(hv.getRepresentative());
            for (Varnode inst : hv.getInstances()) {
                if (inst != null) seeds.add(inst);
            }
        }
        return seeds;
    }

    private static List<String> extractDecompileWarnings(Program p, Function fn, String status, String code) {
        List<String> warnings = new ArrayList<>();
        if (!"complete".equals(status)) {
            warnings.add("decompile_status=" + status);
            return warnings;
        }
        String text = code == null ? "" : code;
        Matcher m = WARNING_COMMENT_PATTERN.matcher(text);
        while (m.find()) {
            String msg = m.group(1).replaceAll("\\s+", " ").trim();
            if (!msg.isEmpty()) warnings.add("WARNING: " + msg);
        }
        if (text.contains("UNRECOVERED_JUMPTABLE")) warnings.add("UNRECOVERED_JUMPTABLE present");
        if (text.contains("BADSPACEBASE")) warnings.add("BADSPACEBASE present");
        if (text.contains("in_stack_")) warnings.add("in_stack_* unresolved stack variable present");
        if (text.contains("extraout_")) warnings.add("extraout_* register side-effect present");
        int instrCount = 0;
        InstructionIterator it = p.getListing().getInstructions(fn.getBody(), true);
        while (it.hasNext() && instrCount < 10) {
            it.next();
            instrCount++;
        }
        if (instrCount >= 10) {
            int brace = text.indexOf('{');
            String body = brace >= 0 ? text.substring(brace + 1).replace("}", "").trim() : text.trim();
            if (body.isEmpty() || "return;".equals(body)) {
                warnings.add("trivial decompiled body despite >= 10 instructions");
            }
        }
        return warnings;
    }

    private static String classifyIssueCategory(String status, List<String> warnings) {
        if (!"complete".equals(status)) return status;
        for (String w : warnings) {
            if (w.contains("UNRECOVERED_JUMPTABLE")) return "jumptable";
            if (w.contains("BADSPACEBASE")) return "stack_frame";
            if (w.contains("in_stack_") || w.contains("extraout_")) return "abi_or_var";
            if (w.contains("trivial decompiled body")) return "empty_body";
        }
        return "warning";
    }

    private static List<Map<String, Object>> buildLineMap(ClangTokenGroup markup) {
        List<ClangLine> lines = DecompilerUtils.toLines(markup);
        List<Map<String, Object>> out = new ArrayList<>();
        for (ClangLine line : lines) {
            TreeSet<Address> addrs = new TreeSet<>();
            for (ClangToken tok : line.getAllTokens()) {
                Address a = tok.getMinAddress();
                if (a != null) addrs.add(a);
            }
            if (addrs.isEmpty()) continue;
            Map<String, Object> row = new LinkedHashMap<>();
            row.put("line", line.getLineNumber());
            row.put("min_address", addrs.first().toString());
            row.put("max_address", addrs.last().toString());
            row.put("addresses", addrs.stream().map(Address::toString).toList());
            out.add(row);
        }
        return out;
    }

    private static List<Map<String, Object>> extractHighPcode(Program p, HighFunction hf, boolean[] truncatedOut) {
        List<Map<String, Object>> ops = new ArrayList<>();
        Iterator<PcodeOpAST> it = hf.getPcodeOps();
        while (it.hasNext()) {
            PcodeOpAST op = it.next();
            if (ops.size() >= MAX_PCODE_OPS) {
                truncatedOut[0] = true;
                break;
            }
            ops.add(formatPcodeOp(p, op, null));
        }
        return ops;
    }

    private static List<Map<String, Object>> extractRawPcode(Program p, Function fn, boolean[] truncatedOut) {
        List<Map<String, Object>> ops = new ArrayList<>();
        InstructionIterator it = p.getListing().getInstructions(fn.getBody(), true);
        while (it.hasNext()) {
            Instruction ins = it.next();
            for (PcodeOp op : ins.getPcode()) {
                if (ops.size() >= MAX_PCODE_OPS) {
                    truncatedOut[0] = true;
                    return ops;
                }
                ops.add(formatPcodeOp(p, op, ins));
            }
        }
        return ops;
    }

    private static Map<String, Object> formatPcodeOp(Program p, PcodeOp op, Instruction ins) {
        Map<String, Object> row = new LinkedHashMap<>();
        SequenceNumber seq = op.getSeqnum();
        if (seq != null && seq.getTarget() != null) {
            row.put("address", seq.getTarget().toString());
            row.put("seq", seq.getTime());
        } else if (ins != null) {
            row.put("address", ins.getAddress().toString());
        }
        if (ins != null) {
            row.put("instruction", ins.toString());
        }
        row.put("mnemonic", op.getMnemonic());
        row.put("output", formatVarnode(p, op.getOutput()));
        List<String> inputs = new ArrayList<>(op.getNumInputs());
        for (Varnode in : op.getInputs()) {
            inputs.add(formatVarnode(p, in));
        }
        row.put("inputs", inputs);
        return row;
    }

    private static String formatVarnode(Program p, Varnode vn) {
        if (vn == null) return null;
        if (vn.isConstant()) return "const(0x" + Long.toHexString(vn.getOffset()) + ":" + vn.getSize() + ")";
        if (vn.isRegister()) {
            Register reg = p.getRegister(vn);
            return reg != null ? reg.getName() : "reg(0x" + Long.toHexString(vn.getOffset()) + ":" + vn.getSize() + ")";
        }
        HighVariable hv = vn.getHigh();
        if (hv != null && hv.getName() != null && !hv.getName().isBlank()) {
            return hv.getName() + ":" + vn.getSize();
        }
        if (vn.isUnique()) return "unique(0x" + Long.toHexString(vn.getOffset()) + ":" + vn.getSize() + ")";
        if (vn.isAddress()) return "ram(" + vn.getAddress() + ":" + vn.getSize() + ")";
        return vn.toString();
    }

    Map<String, Object> disassemble(Map<String, Object> args) throws Exception {
        String target = ApiError.reqStr(args, "target");
        int maxInstr = ApiError.optInt(args, "max_instructions", 100, 1, 400);
        OffsetCursor cursor = ApiError.decodeCursor(gson, args == null ? null : args.get("cursor"), OffsetCursor.class);
        int start = cursor == null ? 0 : Math.max(0, cursor.offset());

        return ws.withReadLock(() -> {
            Program p = ws.program();
            Address rawAddr = ws.parseAddress(target);
            Function fn = null;
            if (rawAddr != null) fn = p.getFunctionManager().getFunctionAt(rawAddr);
            if (fn == null && !ProgramWorkspace.hasExplicitAddressPrefix(target)) {
                fn = ws.resolveFunctionByNameOrNull(target);
            }
            if (fn == null && rawAddr == null) fn = ws.resolveFunction(target);

            InstructionIterator it;
            String scopeLabel;
            if (fn != null) {
                it = p.getListing().getInstructions(fn.getBody(), true);
                scopeLabel = fn.getName() + " @ " + fn.getEntryPoint();
            } else {
                Address startAddr = rawAddr != null ? rawAddr : ws.resolveFunction(target).getEntryPoint();
                if (p.getListing().getInstructionContaining(startAddr) == null) {
                    throw new ApiError("NOT_FOUND", "No instruction at " + target + ": the address is unmapped, "
                            + "holds data or is not disassembled. Use read_memory for its bytes", null);
                }
                it = p.getListing().getInstructions(startAddr, true);
                scopeLabel = startAddr.toString();
            }

            int skipped = 0;
            while (skipped < start && it.hasNext()) {
                it.next();
                skipped++;
            }

            List<Map<String, Object>> rows = new ArrayList<>();
            int taken = 0;
            while (taken < maxInstr && it.hasNext()) {
                Instruction ins = it.next();
                Map<String, Object> row = new LinkedHashMap<>();
                row.put("address", ins.getAddress().toString());
                try {
                    row.put("bytes", HexFormat.of().formatHex(ins.getBytes()));
                } catch (MemoryAccessException e) {
                    row.put("bytes", "");
                }
                String mnemonic = ins.getMnemonicString();
                String full = ins.toString();
                String operands = full.length() > mnemonic.length() ? full.substring(mnemonic.length()).trim() : "";
                row.put("mnemonic", mnemonic);
                row.put("operands", operands);
                String pre = ins.getComment(CommentType.PRE);
                String eol = ins.getComment(CommentType.EOL);
                if (pre != null && !pre.isEmpty()) row.put("pre_comment", pre);
                if (eol != null && !eol.isEmpty()) row.put("eol_comment", eol);
                List<Equate> eqs = p.getEquateTable().getEquates(ins.getAddress());
                if (eqs != null && !eqs.isEmpty()) {
                    List<Map<String, Object>> eqRows = new ArrayList<>(eqs.size());
                    for (Equate eq : eqs) {
                        eqRows.add(Map.of(
                                "name", eq.getName(),
                                "value", eq.getValue(),
                                "hex", "0x" + Long.toHexString(eq.getValue())));
                    }
                    row.put("equates", eqRows);
                }
                rows.add(row);
                taken++;
            }
            Map<String, Object> out = new LinkedHashMap<>();
            out.put("ok", true);
            out.put("version", store.currentVersion());
            out.put("scope", scopeLabel);
            out.put("instructions", rows);
            if (it.hasNext()) out.put("next_cursor", ApiError.encodeCursor(gson, new OffsetCursor(start + taken)));
            return out;
        });
    }

    Map<String, Object> getXrefs(Map<String, Object> args) throws Exception {
        String target = ApiError.reqStr(args, "target");
        String kind = ApiError.optStr(args, "kind");
        if (kind == null) kind = "all";
        if (!List.of("callers", "callees", "to", "from", "all").contains(kind)) {
            throw new ApiError("INVALID_ARGUMENT", "kind must be callers, callees, to, from, or all", null);
        }
        int limit = ApiError.optInt(args, "limit", 50, 1, MAX_LIST_LIMIT);
        OffsetCursor cursor = ApiError.decodeCursor(gson, args == null ? null : args.get("cursor"), OffsetCursor.class);
        int start = cursor == null ? 0 : Math.max(0, cursor.offset());
        final String finalKind = kind;

        return ws.withReadLock(() -> {
            Program p = ws.program();
            Address addr = ws.parseAddress(target);
            Function fn = addr != null ? p.getFunctionManager().getFunctionAt(addr) : ws.resolveFunction(target);
            if (fn == null && addr != null && !ProgramWorkspace.hasExplicitAddressPrefix(target)) {
                fn = ws.resolveFunctionByNameOrNull(target);
                if (fn != null) addr = fn.getEntryPoint();
            }
            if (addr == null && fn != null) addr = fn.getEntryPoint();
            if (addr == null) throw new ApiError("NOT_FOUND", "Target address or function not found: " + target, null);

            List<Map<String, Object>> xrefs = new ArrayList<>();
            if (fn != null && ("callers".equals(finalKind) || "all".equals(finalKind))) {
                for (Function caller : fn.getCallingFunctions(TaskMonitor.DUMMY)) {
                    xrefs.add(Map.of("kind", "caller", "address", caller.getEntryPoint().toString(), "name", caller.getName()));
                }
            }
            if (fn != null && ("callees".equals(finalKind) || "all".equals(finalKind))) {
                for (Function callee : fn.getCalledFunctions(TaskMonitor.DUMMY)) {
                    xrefs.add(Map.of("kind", "callee", "address", callee.getEntryPoint().toString(), "name", callee.getName()));
                }
            }
            if ("to".equals(finalKind) || "all".equals(finalKind)) {
                var refs = p.getReferenceManager().getReferencesTo(addr);
                while (refs.hasNext()) {
                    Reference r = refs.next();
                    Map<String, Object> row = new LinkedHashMap<>();
                    row.put("kind", "to");
                    row.put("from_address", r.getFromAddress().toString());
                    row.put("to_address", r.getToAddress().toString());
                    row.put("ref_type", r.getReferenceType().getName());
                    Function fromFn = p.getFunctionManager().getFunctionContaining(r.getFromAddress());
                    if (fromFn != null) {
                        row.put("from_function", fromFn.getName());
                        row.put("from_function_address", fromFn.getEntryPoint().toString());
                    }
                    xrefs.add(row);
                }
            }
            if ("from".equals(finalKind) || "all".equals(finalKind)) {
                if (fn != null) {
                    InstructionIterator it = p.getListing().getInstructions(fn.getBody(), true);
                    while (it.hasNext()) {
                        for (Reference r : p.getReferenceManager().getReferencesFrom(it.next().getAddress())) {
                            xrefs.add(fromRefRow(p, r));
                        }
                    }
                } else {
                    for (Reference r : p.getReferenceManager().getReferencesFrom(addr)) {
                        xrefs.add(fromRefRow(p, r));
                    }
                }
            }

            int pageStart = Math.min(start, xrefs.size());
            int end = pageStart + Math.min(limit, xrefs.size() - pageStart);
            Map<String, Object> out = new LinkedHashMap<>();
            out.put("ok", true);
            out.put("version", store.currentVersion());
            out.put("target", addr.toString());
            out.put("total", xrefs.size());
            out.put("xrefs", xrefs.subList(pageStart, end));
            if (end < xrefs.size()) out.put("next_cursor", ApiError.encodeCursor(gson, new OffsetCursor(end)));
            return out;
        });
    }

    private static Map<String, Object> fromRefRow(Program p, Reference r) {
        Map<String, Object> row = new LinkedHashMap<>();
        row.put("kind", "from");
        row.put("from_address", r.getFromAddress().toString());
        row.put("to_address", r.getToAddress().toString());
        row.put("ref_type", r.getReferenceType().getName());
        Symbol sym = p.getSymbolTable().getPrimarySymbol(r.getToAddress());
        if (sym != null) row.put("to_symbol", sym.getName());
        Function toFn = p.getFunctionManager().getFunctionAt(r.getToAddress());
        row.put("to_is_function", toFn != null);
        if (toFn != null) row.put("to_function_address", toFn.getEntryPoint().toString());
        return row;
    }

    Map<String, Object> readMemory(Map<String, Object> args) throws Exception {
        String addrStr = ApiError.reqStr(args, "address");
        int size = ApiError.optInt(args, "size", 64, 1, MAX_MEMORY_BYTES);
        String format = ApiError.optStr(args, "format");
        if (format == null) format = "hex";
        if (!List.of("hex", "utf8", "u32", "u64").contains(format)) {
            throw new ApiError("INVALID_ARGUMENT", "format must be hex, utf8, u32, or u64", null);
        }
        final String fmt = format;

        return ws.withReadLock(() -> {
            Address addr = ws.parseAddress(addrStr);
            if (addr == null) throw new ApiError("INVALID_ARGUMENT",
                    "Invalid address: " + addrStr + ". Use a hex address such as 0x401000", null);
            MemoryBlock blk = ws.program().getMemory().getBlock(addr);
            if (blk == null) throw new ApiError("NOT_FOUND",
                    "Unmapped memory address: " + addrStr + ". program_info lists the mapped segments", null);
            if (!blk.isInitialized()) {
                throw new ApiError("MEMORY_READ_FAILED",
                        "Memory at " + addrStr + " is uninitialized (" + blk.getName() + ")", null);
            }
            long available = blk.getEnd().subtract(addr) + 1L;
            int readSize = (int) Math.min(size, Math.max(1L, available));
            byte[] buf = new byte[readSize];
            try {
                int read = ws.program().getMemory().getBytes(addr, buf);
                if (read < buf.length) buf = java.util.Arrays.copyOf(buf, read);
            } catch (MemoryAccessException e) {
                throw new ApiError("MEMORY_READ_FAILED", "Cannot read memory at " + addrStr + ": " + e.getMessage(), null);
            }
            Map<String, Object> out = new LinkedHashMap<>();
            out.put("ok", true);
            out.put("version", store.currentVersion());
            out.put("address", addr.toString());
            out.put("size", buf.length);
            out.put("format", fmt);
            out.put("hex", HexFormat.ofDelimiter(" ").formatHex(buf));
            if ("utf8".equals(fmt)) {
                out.put("utf8", new String(buf, StandardCharsets.UTF_8));
            } else if ("u32".equals(fmt) || "u64".equals(fmt)) {
                ByteOrder order = ws.program().getMemory().isBigEndian() ? ByteOrder.BIG_ENDIAN : ByteOrder.LITTLE_ENDIAN;
                ByteBuffer bb = ByteBuffer.wrap(buf).order(order);
                int stride = "u32".equals(fmt) ? 4 : 8;
                List<String> values = new ArrayList<>();
                while (bb.remaining() >= stride) {
                    long v = stride == 4 ? Integer.toUnsignedLong(bb.getInt()) : bb.getLong();
                    values.add("0x" + Long.toHexString(v));
                }
                out.put("values", values);
            }
            return out;
        });
    }

    Map<String, Object> searchCode(Map<String, Object> args) throws Exception {
        String query = ApiError.reqStr(args, "query");
        String scope = ApiError.reqStr(args, "scope");
        if (!List.of("pseudocode", "disassembly", "bytes").contains(scope)) {
            throw new ApiError("INVALID_ARGUMENT", "scope must be pseudocode, disassembly, or bytes", null);
        }
        int limit = ApiError.optInt(args, "limit", 20, 1, 50);
        SearchCursor cursor = ApiError.decodeCursor(gson, args == null ? null : args.get("cursor"), SearchCursor.class);
        if (cursor != null && (!query.equals(cursor.query()) || !scope.equals(cursor.scope()))) {
            throw new ApiError("INVALID_CURSOR", "Cursor does not match query/scope", null);
        }

        return ws.withReadLock(() -> switch (scope) {
            case "bytes" -> searchBytes(query, limit, cursor);
            case "disassembly" -> searchDisassembly(query, limit, cursor);
            case "pseudocode" -> searchPseudocode(query, limit, cursor);
            default -> throw new ApiError("INVALID_ARGUMENT", "Invalid scope", null);
        });
    }

    private Map<String, Object> searchBytes(String query, int limit, SearchCursor cursor) {
        String compact = query.replaceAll("\\s+", "");
        if (compact.isEmpty() || compact.length() % 2 != 0 || compact.length() > 128) {
            throw new ApiError("INVALID_ARGUMENT", "bytes query must be 1..64 hex byte pairs (?? allowed)", null);
        }
        int len = compact.length() / 2;
        byte[] pattern = new byte[len];
        byte[] mask = new byte[len];
        for (int i = 0; i < len; i++) {
            String pair = compact.substring(i * 2, i * 2 + 2);
            if ("??".equals(pair)) {
                pattern[i] = 0;
                mask[i] = 0;
            } else {
                try {
                    pattern[i] = (byte) Integer.parseInt(pair, 16);
                    mask[i] = (byte) 0xff;
                } catch (NumberFormatException e) {
                    throw new ApiError("INVALID_ARGUMENT", "Invalid hex byte: " + pair, null);
                }
            }
        }
        Program p = ws.program();
        Address min = p.getMemory().getMinAddress();
        Address max = p.getMemory().getMaxAddress();
        Address start = cursor != null && cursor.nextAddress() != null ? ws.parseAddress(cursor.nextAddress()) : min;
        List<Map<String, Object>> matches = new ArrayList<>();
        Address nextCursorAddr = null;

        Address current = start;
        while (current != null && max != null && current.compareTo(max) <= 0 && matches.size() < limit) {
            Address hit = p.getMemory().findBytes(current, max, pattern, mask, true, TaskMonitor.DUMMY);
            if (hit == null) break;
            Map<String, Object> row = new LinkedHashMap<>();
            row.put("address", hit.toString());
            Function fn = p.getFunctionManager().getFunctionContaining(hit);
            if (fn != null) row.put("function", fn.getName());
            matches.add(row);
            try {
                current = hit.addNoWrap(1);
                nextCursorAddr = current;
            } catch (Exception e) {
                nextCursorAddr = null;
                break;
            }
        }
        Map<String, Object> out = new LinkedHashMap<>();
        out.put("ok", true);
        out.put("version", store.currentVersion());
        out.put("scope", "bytes");
        out.put("matches", matches);
        if (matches.size() == limit && nextCursorAddr != null) {
            out.put("next_cursor", ApiError.encodeCursor(gson, new SearchCursor(query, "bytes", nextCursorAddr.toString(), 0)));
        }
        return out;
    }

    private Map<String, Object> searchDisassembly(String query, int limit, SearchCursor cursor) {
        Program p = ws.program();
        String folded = query.toLowerCase(Locale.ROOT);
        Address start = cursor != null && cursor.nextAddress() != null
                ? ws.parseAddress(cursor.nextAddress())
                : p.getMemory().getMinAddress();
        InstructionIterator it = start != null ? p.getListing().getInstructions(start, true) : p.getListing().getInstructions(true);
        List<Map<String, Object>> matches = new ArrayList<>();
        int scanned = 0;
        Address lastSeen = null;
        while (it.hasNext() && matches.size() < limit && scanned < 5000) {
            Instruction ins = it.next();
            scanned++;
            lastSeen = ins.getAddress();
            String text = ins.getAddress() + " " + ins;
            if (text.toLowerCase(Locale.ROOT).contains(folded)) {
                Map<String, Object> row = new LinkedHashMap<>();
                row.put("address", ins.getAddress().toString());
                row.put("instruction", ins.toString());
                Function fn = p.getFunctionManager().getFunctionContaining(ins.getAddress());
                if (fn != null) row.put("function", fn.getName());
                matches.add(row);
            }
        }
        Map<String, Object> out = new LinkedHashMap<>();
        out.put("ok", true);
        out.put("version", store.currentVersion());
        out.put("scope", "disassembly");
        out.put("scanned", scanned);
        out.put("matches", matches);
        if (it.hasNext() && lastSeen != null) {
            try {
                Address next = lastSeen.addNoWrap(1);
                out.put("next_cursor", ApiError.encodeCursor(gson, new SearchCursor(query, "disassembly", next.toString(), 0)));
            } catch (Exception ignored) {}
        }
        return out;
    }

    private Map<String, Object> searchPseudocode(String query, int limit, SearchCursor cursor) throws InterruptedException {
        String folded = query.toLowerCase(Locale.ROOT);
        int fnOffset = cursor == null ? 0 : Math.max(0, cursor.offset());
        FunctionIterator it = ws.program().getFunctionManager().getFunctions(true);
        int pos = 0;
        while (pos < fnOffset && it.hasNext()) {
            it.next();
            pos++;
        }
        List<Map<String, Object>> matches = new ArrayList<>();
        int scanned = 0;
        long deadline = System.nanoTime() + PSEUDOCODE_SEARCH_BUDGET_NANOS;
        boolean paused = false;
        while (it.hasNext() && scanned < 25 && matches.size() < limit) {
            if (System.nanoTime() - deadline >= 0) break;
            Function fn = it.next();
            boolean isExt = isExternalFunction(ws.program(), fn);
            ProgramWorkspace.CachedDecompile res = isExt ? null
                    : ws.decompileCached(fn, SEARCH_DECOMPILE_TIMEOUT_SEC, deadline);
            if (!isExt && res == null) {
                paused = true;
                break;
            }
            pos++;
            scanned++;
            if (res == null) continue;
            if (!"complete".equals(res.status()) || res.code() == null) continue;
            int idx = res.code().toLowerCase(Locale.ROOT).indexOf(folded);
            if (idx >= 0) {
                int s = Math.max(0, idx - 60);
                int e = Math.min(res.code().length(), idx + query.length() + 100);
                matches.add(Map.of(
                        "address", fn.getEntryPoint().toString(),
                        "name", fn.getName(),
                        "excerpt", res.code().substring(s, e).strip()));
            }
        }
        Map<String, Object> out = new LinkedHashMap<>();
        out.put("ok", true);
        out.put("version", store.currentVersion());
        out.put("scope", "pseudocode");
        out.put("scanned_functions", scanned);
        out.put("matches", matches);
        if (paused && scanned == 0) {
            throw new ApiError("DECOMPILER_BUSY", "Decompile budget exhausted. Retry this search page.", null);
        }
        if (paused || it.hasNext()) {
            out.put("next_cursor", ApiError.encodeCursor(gson, new SearchCursor(query, "pseudocode", null, pos)));
        }
        return out;
    }

    Map<String, Object> getType(Map<String, Object> args) throws Exception {
        String query = ApiError.reqStr(args, "query");
        boolean exact = ApiError.optBool(args, "exact", false);
        int limit = ApiError.optInt(args, "limit", 20, 1, 50);
        OffsetCursor cursor = ApiError.decodeCursor(gson, args == null ? null : args.get("cursor"), OffsetCursor.class);
        int start = cursor == null ? 0 : Math.max(0, cursor.offset());
        String folded = query.toLowerCase(Locale.ROOT);

        return ws.withReadLock(() -> {
            Map<String, DataType> byPath = new LinkedHashMap<>();
            for (var dtm : List.of(ws.program().getDataTypeManager(), BuiltInDataTypeManager.getDataTypeManager())) {
                Iterator<DataType> it = dtm.getAllDataTypes();
                while (it.hasNext()) {
                    DataType dt = it.next();
                    if (exact) {
                        if (dt.getName().equalsIgnoreCase(query) || dt.getPathName().equalsIgnoreCase(query)) {
                            byPath.putIfAbsent(dt.getPathName(), dt);
                        }
                    } else if (dt.getName().toLowerCase(Locale.ROOT).contains(folded)
                            || dt.getPathName().toLowerCase(Locale.ROOT).contains(folded)) {
                        byPath.putIfAbsent(dt.getPathName(), dt);
                    }
                }
            }
            List<DataType> found = new ArrayList<>(byPath.values());
            found.sort(Comparator.comparing(DataType::getPathName, String.CASE_INSENSITIVE_ORDER));
            int pageStart = Math.min(start, found.size());
            int end = pageStart + Math.min(limit, found.size() - pageStart);
            List<Map<String, Object>> page = new ArrayList<>(end - pageStart);
            for (int i = pageStart; i < end; i++) page.add(describeType(found.get(i)));
            Map<String, Object> out = new LinkedHashMap<>();
            out.put("ok", true);
            out.put("version", store.currentVersion());
            out.put("total", found.size());
            out.put("types", page);
            if (end < found.size()) out.put("next_cursor", ApiError.encodeCursor(gson, new OffsetCursor(end)));
            return out;
        });
    }

    static Map<String, Object> describeType(DataType type) {
        Map<String, Object> row = new LinkedHashMap<>();
        row.put("name", type.getName());
        row.put("path", type.getPathName());
        row.put("kind", typeKind(type));
        row.put("size", type.getLength());
        row.put("description", type.getDescription() == null ? "" : type.getDescription());
        if (type instanceof Composite composite) {
            DataTypeComponent[] comps = composite.getComponents();
            int cap = Math.min(comps.length, TYPE_COMPONENTS_CAP);
            List<Map<String, Object>> fields = new ArrayList<>(cap);
            for (int i = 0; i < cap; i++) {
                DataTypeComponent c = comps[i];
                Map<String, Object> f = new LinkedHashMap<>();
                f.put("ordinal", c.getOrdinal());
                f.put("offset", c.getOffset());
                f.put("name", c.getFieldName() == null ? c.getDefaultFieldName() : c.getFieldName());
                f.put("type", c.getDataType().getDisplayName());
                f.put("path", c.getDataType().getPathName());
                f.put("size", c.getLength());
                if (c.getComment() != null) f.put("comment", c.getComment());
                fields.add(f);
            }
            row.put("fields", fields);
            row.put("fields_truncated", comps.length > cap);
        } else if (type instanceof ghidra.program.model.data.Enum en) {
            String[] names = en.getNames();
            int cap = Math.min(names.length, TYPE_COMPONENTS_CAP);
            List<Map<String, Object>> entries = new ArrayList<>(cap);
            for (int i = 0; i < cap; i++) entries.add(Map.of("name", names[i], "value", en.getValue(names[i])));
            row.put("values", entries);
            row.put("values_truncated", names.length > cap);
        } else if (type instanceof TypeDef td) {
            row.put("base_type", td.getDataType().getDisplayName());
            row.put("base_path", td.getDataType().getPathName());
        } else if (type instanceof Pointer ptr && ptr.getDataType() != null) {
            row.put("points_to", ptr.getDataType().getDisplayName());
            row.put("points_to_path", ptr.getDataType().getPathName());
        } else if (type instanceof Array arr) {
            row.put("element_type", arr.getDataType().getDisplayName());
            row.put("element_count", arr.getNumElements());
        }
        return row;
    }

    private static String typeKind(DataType type) {
        if (type instanceof Structure) return "structure";
        if (type instanceof Union) return "union";
        if (type instanceof Composite) return "composite";
        if (type instanceof ghidra.program.model.data.Enum) return "enum";
        if (type instanceof TypeDef) return "typedef";
        if (type instanceof Pointer) return "pointer";
        if (type instanceof Array) return "array";
        return "scalar";
    }
}

package org.esperware.ghidramcp;

import generic.jar.ResourceFile;
import ghidra.app.cmd.function.ApplyFunctionDataTypesCmd;
import ghidra.app.decompiler.DecompileOptions;
import ghidra.app.plugin.core.analysis.AutoAnalysisManager;
import ghidra.app.plugin.core.analysis.ConstantPropagationAnalyzer;
import ghidra.app.plugin.core.analysis.DecompilerFunctionAnalyzer;
import ghidra.app.plugin.core.analysis.DecompilerSwitchAnalyzer;
import ghidra.app.plugin.core.analysis.FindNoReturnFunctionsAnalyzer;
import ghidra.app.plugin.core.analysis.X86Analyzer;
import ghidra.app.script.GhidraScript;
import ghidra.app.script.GhidraScriptProvider;
import ghidra.app.script.GhidraScriptUtil;
import ghidra.app.script.GhidraState;
import ghidra.app.util.importer.LibrarySearchPathManager;
import ghidra.app.util.importer.MessageLog;
import ghidra.app.util.importer.ProgramLoader;
import ghidra.app.util.opinion.ElfLoader;
import ghidra.app.util.opinion.LoadResults;
import ghidra.base.project.GhidraProject;
import ghidra.feature.fid.db.FidFile;
import ghidra.feature.fid.db.FidFileManager;
import ghidra.framework.options.Options;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.address.AddressSetView;
import ghidra.program.model.data.DataTypeManager;
import ghidra.program.model.data.FileDataTypeManager;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionManager;
import ghidra.program.model.listing.Program;
import ghidra.program.model.symbol.SourceType;
import ghidra.program.util.GhidraProgramUtilities;
import ghidra.util.Msg;
import ghidra.util.task.TaskMonitor;
import java.io.IOException;
import java.io.PrintWriter;
import java.io.StringWriter;
import java.nio.charset.StandardCharsets;
import java.nio.file.Path;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashSet;
import java.util.HexFormat;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Set;

/** Canonical maximum-quality Ghidra 12.1.4 import, analysis, and decompiler configuration for Linux x86 ELF. */
final class ProgramAnalyzer {
    static final String ANALYSIS_VERSION = "2";
    static final int DECOMPILE_TIMEOUT_SEC = 120;
    static final int MAX_REANALYSIS_EXTRA_FUNCS = 16;
    private static final int ANALYZER_DECOMPILER_TIMEOUT_SEC = 180;
    private static final String RTTI_SCRIPT = "RecoverClassesFromRTTIScript.java";
    private static final String LINUX_SYSCALL_SCRIPT = "ResolveX86orX64LinuxSyscallsScript.java";
    private static volatile boolean bundleHostAcquired;

    private ProgramAnalyzer() {}

    /** Tracks which functions or addresses changed during a commit so post-edit analysis stays scoped. */
    static final class CommitImpact {
        final Set<Address> signatureChangedFuncs = new LinkedHashSet<>();
        final Set<Address> noReturnToggledFuncs = new LinkedHashSet<>();
        final Set<Address> flagsChangedFuncs = new LinkedHashSet<>();
        final Set<Address> codeOrCfgChangedAddrs = new LinkedHashSet<>();
        final Set<Address> dataOrTypeChangedFuncs = new LinkedHashSet<>();

        boolean isEmpty() {
            return signatureChangedFuncs.isEmpty()
                    && noReturnToggledFuncs.isEmpty()
                    && flagsChangedFuncs.isEmpty()
                    && codeOrCfgChangedAddrs.isEmpty()
                    && dataOrTypeChangedFuncs.isEmpty();
        }
    }

    /** Analyzer passes executed after a commit together with extra caller/referencing functions whose state changed. */
    record ReanalysisResult(List<String> passes, Set<Function> impactedFunctions) {}

    /** Optional external Ghidra assets attached at import/analysis time and hashed into the cache key. */
    record ExternalAssets(List<Path> gdtFiles, List<Path> fidbFiles, List<Path> libraryPaths) {
        ExternalAssets {
            gdtFiles = normalizePaths(gdtFiles);
            fidbFiles = normalizePaths(fidbFiles);
            libraryPaths = normalizePaths(libraryPaths);
        }

        static ExternalAssets empty() {
            return new ExternalAssets(List.of(), List.of(), List.of());
        }

        String fingerprint() throws Exception {
            MessageDigest md = MessageDigest.getInstance("SHA-256");
            update(md, "analysis_version=" + ANALYSIS_VERSION);
            for (String hash : sortedFileHashes(gdtFiles)) {
                update(md, "gdt=" + hash);
            }
            for (String hash : sortedFileHashes(fidbFiles)) {
                update(md, "fidb=" + hash);
            }
            List<String> libs = libraryPaths.stream().map(Path::toString).sorted().toList();
            for (String lib : libs) {
                update(md, "lib=" + lib);
            }
            return HexFormat.of().formatHex(md.digest());
        }

        private static List<Path> normalizePaths(List<Path> raw) {
            if (raw == null || raw.isEmpty()) return List.of();
            return raw.stream().map(p -> p.toAbsolutePath().normalize()).toList();
        }

        private static List<String> sortedFileHashes(List<Path> files) throws Exception {
            if (files.isEmpty()) return List.of();
            List<String> hashes = new ArrayList<>(files.size());
            for (Path file : files) {
                hashes.add(ProgramWorkspace.sha256File(file));
            }
            Collections.sort(hashes);
            return hashes;
        }

        private static void update(MessageDigest md, String line) {
            md.update(line.getBytes(StandardCharsets.UTF_8));
            md.update((byte) '\n');
        }
    }

    /** Imports a binary via ProgramLoader with optional shared-library paths, then reopens it under GhidraProject. */
    static Program importProgram(GhidraProject project, Path binaryPath, String binaryName, ExternalAssets assets)
            throws Exception {
        MessageLog log = new MessageLog();
        String savedName;
        synchronized (ProgramAnalyzer.class) {
            String[] prevLibPaths = LibrarySearchPathManager.getLibraryPaths();
            try {
                var builder = ProgramLoader.builder()
                        .source(binaryPath.toFile())
                        .project(project.getProject())
                        .projectFolderPath("/")
                        .name(binaryName)
                        .log(log)
                        .monitor(TaskMonitor.DUMMY);
                if (!assets.libraryPaths().isEmpty()) {
                    String[] searchPaths = assets.libraryPaths().stream().map(Path::toString).toArray(String[]::new);
                    LibrarySearchPathManager.setLibraryPaths(searchPaths);
                    // Loader args match Option.getArg() strings, not display names.
                    builder.addLoaderArg("-loader-loadLibraries", "true");
                    builder.addLoaderArg("-loader-libraryDestinationFolder", "/libs");
                }
                try (LoadResults<Program> loaded = builder.load()) {
                    if (loaded == null || loaded.size() == 0) {
                        throw new IOException("Ghidra could not import " + binaryPath);
                    }
                    loaded.save(TaskMonitor.DUMMY);
                    savedName = loaded.getPrimary().getName();
                }
            } finally {
                if (!assets.libraryPaths().isEmpty()) {
                    LibrarySearchPathManager.setLibraryPaths(prevLibPaths);
                }
            }
        }
        Program program = project.openProgram("/", savedName, false);
        if (program == null) {
            throw new IOException("Could not open imported program " + savedName);
        }
        return program;
    }

    /** Runs the canonical multi-pass Ghidra analysis pipeline on a freshly imported program. */
    static void analyze(GhidraProject project, Program program, ExternalAssets assets) {
        attachFidbs(assets.fidbFiles());
        runPrimaryAutoAnalysis(program);
        applyGdtArchives(program, assets.gdtFiles());
        runPostAnalysisScripts(project, program);
        runDecompilerParamIdSecondPass(program);
    }

    /** Builds tuned DecompileOptions applied to every pooled DecompInterface before opening a program. */
    static DecompileOptions buildDecompileOptions(Program program) {
        DecompileOptions opts = new DecompileOptions();
        opts.grabFromProgram(program);
        opts.setNullToken(true);
        opts.setInplaceTokens(true);
        opts.setNoCastPrint(false);
        opts.setDefaultTimeout(DECOMPILE_TIMEOUT_SEC);
        opts.setMaxInstructions(500_000);
        opts.setMaxJumpTableEntries(4096);
        opts.setMaxPayloadMBytes(200);
        return opts;
    }

    /**
     * Runs targeted analyzer passes inside the caller's open transaction for the impacted slice of a commit.
     * Callers and newly fixed functions are returned so the commit records every propagated pseudocode diff.
     */
    static ReanalysisResult reanalyzeAfterCommit(Program program, CommitImpact impact) {
        if (impact == null || impact.isEmpty()) {
            return new ReanalysisResult(List.of(), Set.of());
        }
        Options analysisOpts = program.getOptions(Program.ANALYSIS_PROPERTIES);
        FunctionManager fm = program.getFunctionManager();
        Set<Function> impacted = new LinkedHashSet<>();
        Set<String> passes = new LinkedHashSet<>();

        AddressSet codeSet = new AddressSet();
        for (Address addr : impact.codeOrCfgChangedAddrs) {
            Function fn = fm.getFunctionContaining(addr);
            if (fn != null) {
                codeSet.add(fn.getBody());
                impacted.add(fn);
            } else {
                codeSet.addRange(addr, addr);
            }
        }
        if (!codeSet.isEmpty()) {
            if (runConstantPropagationPass(program, analysisOpts, codeSet)) {
                passes.add("constant_propagation");
            }
            if (runSwitchAnalysisPass(program, analysisOpts, codeSet)) {
                passes.add("decompiler_switch");
            }
        }

        if (!impact.noReturnToggledFuncs.isEmpty()) {
            AddressSet nrSet = new AddressSet();
            int callersAdded = 0;
            for (Address fnAddr : impact.noReturnToggledFuncs) {
                Function fn = fm.getFunctionAt(fnAddr);
                if (fn == null) continue;
                nrSet.add(fn.getBody());
                impacted.add(fn);
                for (Function caller : fn.getCallingFunctions(TaskMonitor.DUMMY)) {
                    if (callersAdded >= MAX_REANALYSIS_EXTRA_FUNCS) break;
                    nrSet.add(caller.getBody());
                    if (impacted.add(caller)) callersAdded++;
                }
            }
            if (!nrSet.isEmpty() && runNoReturnPass(program, analysisOpts, nrSet)) {
                passes.add("noreturn_propagation");
            }
        }

        if (!impact.dataOrTypeChangedFuncs.isEmpty()) {
            AddressSet dataSet = new AddressSet();
            int added = 0;
            for (Address fnAddr : impact.dataOrTypeChangedFuncs) {
                if (added >= MAX_REANALYSIS_EXTRA_FUNCS) break;
                Function fn = fm.getFunctionAt(fnAddr);
                if (fn == null) fn = fm.getFunctionContaining(fnAddr);
                if (fn == null) continue;
                impacted.add(fn);
                if (!codeSet.contains(fn.getBody())) {
                    dataSet.add(fn.getBody());
                    added++;
                }
            }
            if (!dataSet.isEmpty() && runConstantPropagationPass(program, analysisOpts, dataSet)) {
                passes.add("constant_propagation");
            }
        }

        AddressSet paramIdSet = new AddressSet();
        Set<Address> callerTargets = new LinkedHashSet<>();
        callerTargets.addAll(impact.signatureChangedFuncs);
        callerTargets.addAll(impact.flagsChangedFuncs);
        callerTargets.addAll(impact.noReturnToggledFuncs);
        int paramCallers = 0;
        for (Address targetAddr : callerTargets) {
            if (paramCallers >= MAX_REANALYSIS_EXTRA_FUNCS) break;
            Function targetFn = fm.getFunctionAt(targetAddr);
            if (targetFn == null) continue;
            for (Function caller : targetFn.getCallingFunctions(TaskMonitor.DUMMY)) {
                if (paramCallers >= MAX_REANALYSIS_EXTRA_FUNCS) break;
                paramIdSet.add(caller.getBody());
                if (impacted.add(caller)) paramCallers++;
            }
        }
        for (Address addr : impact.codeOrCfgChangedAddrs) {
            Function fn = fm.getFunctionContaining(addr);
            if (fn != null) {
                paramIdSet.add(fn.getBody());
                impacted.add(fn);
            }
        }
        if (!paramIdSet.isEmpty() && runScopedParamIdPass(program, analysisOpts, paramIdSet)) {
            passes.add("decompiler_param_id");
        }

        return new ReanalysisResult(List.copyOf(passes), impacted);
    }

    private static boolean runConstantPropagationPass(Program program, Options analysisOpts, AddressSetView set) {
        try {
            ConstantPropagationAnalyzer analyzer = program.getLanguageID().getIdAsString().startsWith("x86:")
                    ? new X86Analyzer()
                    : new ConstantPropagationAnalyzer();
            if (!analyzer.canAnalyze(program)) return false;
            analyzer.optionsChanged(analysisOpts.getOptions(analyzer.getName()), program);
            analyzer.added(program, set, TaskMonitor.DUMMY, new MessageLog());
            return true;
        } catch (Exception ex) {
            Msg.warn(ProgramAnalyzer.class, "Scoped constant propagation pass failed: " + ex.getMessage());
            return false;
        }
    }

    private static boolean runSwitchAnalysisPass(Program program, Options analysisOpts, AddressSetView set) {
        try {
            DecompilerSwitchAnalyzer analyzer = new DecompilerSwitchAnalyzer();
            if (!analyzer.canAnalyze(program)) return false;
            analyzer.optionsChanged(analysisOpts.getOptions("Decompiler Switch Analysis"), program);
            analyzer.added(program, set, TaskMonitor.DUMMY, new MessageLog());
            return true;
        } catch (Exception ex) {
            Msg.warn(ProgramAnalyzer.class, "Scoped switch analysis pass failed: " + ex.getMessage());
            return false;
        }
    }

    private static boolean runNoReturnPass(Program program, Options analysisOpts, AddressSetView set) {
        try {
            FindNoReturnFunctionsAnalyzer analyzer = new FindNoReturnFunctionsAnalyzer();
            analyzer.optionsChanged(analysisOpts.getOptions(analyzer.getName()), program);
            analyzer.added(program, set, TaskMonitor.DUMMY, new MessageLog());
            return true;
        } catch (Exception ex) {
            Msg.warn(ProgramAnalyzer.class, "Scoped noreturn pass failed: " + ex.getMessage());
            return false;
        }
    }

    private static boolean runScopedParamIdPass(Program program, Options analysisOpts, AddressSetView set) {
        try {
            DecompilerFunctionAnalyzer analyzer = new DecompilerFunctionAnalyzer();
            analyzer.optionsChanged(analysisOpts.getOptions("Decompiler Parameter ID"), program);
            analyzer.added(program, set, TaskMonitor.DUMMY, new MessageLog());
            return true;
        } catch (Exception ex) {
            Msg.warn(ProgramAnalyzer.class, "Scoped Decompiler Parameter ID pass failed: " + ex.getMessage());
            return false;
        }
    }

    private static void attachFidbs(List<Path> fidbFiles) {
        if (fidbFiles.isEmpty()) return;
        FidFileManager fidMgr = FidFileManager.getInstance();
        Set<Path> known = new HashSet<>();
        for (FidFile existing : fidMgr.getUserAddedFiles()) {
            if (existing.getPath() != null) {
                known.add(Path.of(existing.getPath()).toAbsolutePath().normalize());
            }
        }
        for (Path fidb : fidbFiles) {
            if (known.contains(fidb)) continue;
            FidFile added = fidMgr.addUserFidFile(fidb.toFile());
            if (added != null) {
                added.setActive(true);
                known.add(fidb);
            } else {
                Msg.warn(ProgramAnalyzer.class, "Invalid FID database skipped: " + fidb);
            }
        }
    }

    private static void runPrimaryAutoAnalysis(Program program) {
        AutoAnalysisManager mgr = AutoAnalysisManager.getAnalysisManager(program);
        mgr.initializeOptions();
        Options opts = program.getOptions(Program.ANALYSIS_PROPERTIES);

        setOption(opts, "Decompiler Parameter ID", true);
        setOption(opts, "Decompiler Parameter ID.Analysis Decompiler Timeout (sec)", ANALYZER_DECOMPILER_TIMEOUT_SEC);
        setOption(opts, "Decompiler Parameter ID.Commit Data Types", true);
        // Keep false so unresolved or indirect returns are not prematurely locked as void.
        setOption(opts, "Decompiler Parameter ID.Commit Void Return Values", false);

        setOption(opts, "Variadic Function Signature Override", true);
        setOption(opts, "Variadic Function Signature Override.Create Analysis Bookmarks", true);
        setOption(opts, "Condense Filler Bytes", true);
        setOption(opts, "x86 Constant Reference Analyzer.Create Data from pointer", true);
        setOption(opts, "Shared Return Calls.Allow Conditional Jumps", true);
        setOption(opts, "Reference.Minimum String Length", 3);
        setEnumByName(opts, "ASCII Strings.Minimum String Length", "LEN_4");
        setOption(opts, "Demangler GNU.Timeout (seconds)", 15);
        setOption(opts, "Decompiler Switch Analysis.Analysis Decompiler Timeout (sec)", ANALYZER_DECOMPILER_TIMEOUT_SEC);
        setOption(opts, "Call Convention ID.Analysis Decompiler Timeout (sec)", ANALYZER_DECOMPILER_TIMEOUT_SEC);
        setOption(opts, "DWARF.Add Inlined Functions Comments", true);

        mgr.initializeOptions();
        mgr.reAnalyzeAll(null);
        mgr.startAnalysis(TaskMonitor.DUMMY);
        // AutoAnalysisManager.startAnalysis does not mark the program analyzed; RTTI recovery checks this flag.
        GhidraProgramUtilities.markProgramAnalyzed(program);
    }

    private static void applyGdtArchives(Program program, List<Path> gdtFiles) {
        if (gdtFiles.isEmpty()) return;
        List<FileDataTypeManager> opened = new ArrayList<>(gdtFiles.size());
        try {
            List<DataTypeManager> managers = new ArrayList<>(gdtFiles.size());
            for (Path gdt : gdtFiles) {
                FileDataTypeManager dtm = FileDataTypeManager.openFileArchive(gdt.toFile(), false);
                opened.add(dtm);
                managers.add(dtm);
            }
            int tx = program.startTransaction("Apply external GDT data types");
            boolean ok = false;
            try {
                new ApplyFunctionDataTypesCmd(managers, null, SourceType.ANALYSIS, false, false)
                        .applyTo(program, TaskMonitor.DUMMY);
                ok = true;
            } finally {
                program.endTransaction(tx, ok);
            }
        } catch (Exception ex) {
            Msg.warn(ProgramAnalyzer.class, "Could not apply external GDT archive: " + ex.getMessage());
        } finally {
            for (FileDataTypeManager dtm : opened) {
                try {
                    dtm.close();
                } catch (Exception ignored) {
                }
            }
        }
    }

    private static void runPostAnalysisScripts(GhidraProject project, Program program) {
        ensureBundleHost();
        runHeadlessScript(project, program, RTTI_SCRIPT);
        boolean isElf = ElfLoader.ELF_NAME.equals(program.getExecutableFormat());
        boolean isX86 = program.getLanguageID().getIdAsString().startsWith("x86:");
        if (isElf && isX86) {
            runHeadlessScript(project, program, LINUX_SYSCALL_SCRIPT);
        }
    }

    private static void ensureBundleHost() {
        if (bundleHostAcquired) return;
        synchronized (ProgramAnalyzer.class) {
            if (!bundleHostAcquired) {
                GhidraScriptUtil.acquireBundleHostReference();
                bundleHostAcquired = true;
            }
        }
    }

    private static void runHeadlessScript(GhidraProject project, Program program, String scriptName) {
        ResourceFile scriptFile = GhidraScriptUtil.findScriptByName(scriptName);
        if (scriptFile == null) {
            Msg.warn(ProgramAnalyzer.class, "Ghidra script not found: " + scriptName);
            return;
        }
        int tx = program.startTransaction("Post-analysis: " + scriptName);
        boolean committed = false;
        try {
            GhidraScriptProvider provider = GhidraScriptUtil.getProvider(scriptFile);
            StringWriter buffer = new StringWriter();
            PrintWriter out = new PrintWriter(buffer);
            GhidraScript script = provider.getScriptInstance(scriptFile, out);
            GhidraState state = new GhidraState(null, project.getProject(), program, null, null, null);
            script.execute(state, TaskMonitor.DUMMY, out);
            out.flush();
            committed = true;
        } catch (Exception ex) {
            Msg.warn(ProgramAnalyzer.class, "Post-analysis script " + scriptName + " failed: " + ex.getMessage());
        } finally {
            program.endTransaction(tx, committed);
        }
    }

    private static void runDecompilerParamIdSecondPass(Program program) {
        int tx = program.startTransaction("Decompiler Parameter ID pass 2");
        boolean committed = false;
        try {
            DecompilerFunctionAnalyzer dfa = new DecompilerFunctionAnalyzer();
            Options paramIdOpts = program.getOptions(Program.ANALYSIS_PROPERTIES).getOptions("Decompiler Parameter ID");
            dfa.optionsChanged(paramIdOpts, program);
            dfa.added(program, program.getMemory().getExecuteSet(), TaskMonitor.DUMMY, new MessageLog());
            committed = true;
        } catch (Exception ex) {
            Msg.warn(ProgramAnalyzer.class, "Decompiler Parameter ID second pass failed: " + ex.getMessage());
        } finally {
            program.endTransaction(tx, committed);
        }
    }

    private static void setOption(Options opts, String key, Object val) {
        if (!opts.contains(key)) return;
        // Options in Ghidra 12.1.4 vary between INT_TYPE and LONG_TYPE (e.g. Demangler timeout), so dispatch by schema.
        switch (opts.getType(key)) {
            case BOOLEAN_TYPE -> opts.setBoolean(key, (Boolean) val);
            case INT_TYPE -> opts.setInt(key, ((Number) val).intValue());
            case LONG_TYPE -> opts.setLong(key, ((Number) val).longValue());
            case STRING_TYPE -> opts.setString(key, val.toString());
            default -> Msg.warn(ProgramAnalyzer.class, "Unsupported analyzer option type for " + key + ": " + opts.getType(key));
        }
    }

    @SuppressWarnings({"unchecked", "rawtypes"})
    private static void setEnumByName(Options opts, String key, String enumName) {
        if (!opts.contains(key)) return;
        Object current = opts.getObject(key, null);
        if (current instanceof Enum<?> en) {
            Class enumClass = en.getDeclaringClass();
            opts.setEnum(key, Enum.valueOf(enumClass, enumName));
        }
    }
}

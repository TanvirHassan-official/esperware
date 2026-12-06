package org.esperware.ghidramcp;

import ghidra.app.decompiler.ClangTokenGroup;
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileOptions;
import ghidra.app.decompiler.DecompileResults;
import ghidra.base.project.GhidraProject;
import ghidra.framework.Application;
import ghidra.framework.model.DomainFile;
import ghidra.framework.model.TransactionInfo;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSpace;
import ghidra.program.model.listing.CommentType;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.listing.Parameter;
import ghidra.program.model.listing.Program;
import ghidra.program.model.listing.Variable;
import ghidra.program.model.pcode.HighFunction;
import ghidra.program.model.pcode.HighSymbol;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.Symbol;
import ghidra.program.model.symbol.SymbolType;
import ghidra.util.Msg;
import ghidra.util.task.TaskMonitor;
import ghidra.util.task.TimeoutTaskMonitor;
import java.io.IOException;
import java.io.InputStream;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.HashSet;
import java.util.HexFormat;
import java.util.Iterator;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.TreeMap;
import java.util.UUID;
import java.util.concurrent.ArrayBlockingQueue;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.locks.ReentrantReadWriteLock;

/** Owns the single headless GhidraProject, Program, decompiler pool, decompile cache, and read/write locks. */
final class ProgramWorkspace implements AutoCloseable {
    private static final int MAX_DECOMPILE_CACHE_ENTRIES = 512;
    private static final String PROJECT_OPTIONS = "Esperware";
    private static final String VERSION_OPTION = "History Version";
    private static final String BINARY_HASH_OPTION = "Binary SHA-256";
    private static final String ANALYSIS_VERSION_OPTION = "Analysis Version";
    private static final String ANALYSIS_FINGERPRINT_OPTION = "Analysis Fingerprint";
    private static final String LEGACY_ANALYSIS_VERSION = "1";
    static final long UNTRACKED_VERSION = -1;

    record CachedDecompile(
            String status,
            String code,
            String error,
            List<Map<String, Object>> variables,
            List<Map<String, Object>> globals) {}

    record LiveDecompile(String status, String code, String error, HighFunction highFunction) {}

    record DetailedDecompile(
            String status,
            String code,
            String error,
            HighFunction highFunction,
            ClangTokenGroup markup,
            List<Map<String, Object>> variables,
            List<Map<String, Object>> globals) {}

    static final class RestoreGuard {
        private final ProgramWorkspace ws;
        private final Path backupDir;
        private boolean finalized;

        RestoreGuard(ProgramWorkspace ws, Path backupDir) {
            this.ws = ws;
            this.backupDir = backupDir;
        }

        void commitCleanup() {
            if (finalized) return;
            finalized = true;
            deleteTreeBestEffort(backupDir);
        }

        void rollbackRestore() {
            if (finalized) return;
            finalized = true;
            try {
                ws.closeDecompPool();
                ws.decompileCache.clear();
                if (ws.project != null) {
                    ws.project.close();
                }
                Path failed = ws.workDir.resolve("failed-restore-" + UUID.randomUUID());
                if (Files.exists(ws.projDir)) {
                    moveDir(ws.projDir, failed);
                }
                moveDir(backupDir, ws.projDir);
                GhidraProject origProj = GhidraProject.openProject(ws.projDir.toString(), "workspace", true);
                Program origProg = openSoleProgram(origProj);
                ws.project = origProj;
                ws.program = origProg;
                ws.invalidateCache();
                ws.initDecompPool();
                if (Files.exists(failed)) {
                    deleteTreeBestEffort(failed);
                }
            } catch (Exception ex) {
                ws.recoveryRequired = true;
                Msg.error(ws, "Failed to roll back snapshot restore: " + ex.getMessage(), ex);
            }
        }
    }

    @FunctionalInterface
    interface CheckedWork<T> {
        T run() throws Exception;
    }

    private GhidraProject project;
    private Program program;
    private final String binaryName;
    private final String binarySha256;
    private final String ghidraVersion;
    private final String analysisVersion;
    private final String analysisFingerprint;
    private final int poolSize;
    private final Path workDir;
    private final Path projDir;
    private final Path snapshotsDir;
    private final ReentrantReadWriteLock rwLock = new ReentrantReadWriteLock();
    private final ArrayBlockingQueue<DecompInterface> decompPool;
    private final ConcurrentHashMap<String, CachedDecompile> decompileCache = new ConcurrentHashMap<>();
    private boolean savingVersion;
    private volatile boolean recoveryRequired;

    private ProgramWorkspace(
            GhidraProject project,
            Program program,
            String binaryName,
            String binarySha256,
            String ghidraVersion,
            String analysisVersion,
            String analysisFingerprint,
            int poolSize,
            Path workDir,
            Path projDir) {
        this.project = project;
        this.program = program;
        this.binaryName = binaryName;
        this.binarySha256 = binarySha256;
        this.ghidraVersion = ghidraVersion;
        this.analysisVersion = analysisVersion;
        this.analysisFingerprint = analysisFingerprint;
        this.poolSize = Math.max(1, poolSize);
        this.workDir = workDir;
        this.projDir = projDir;
        this.snapshotsDir = workDir.resolve("snapshots");
        this.decompPool = new ArrayBlockingQueue<>(this.poolSize);
        initDecompPool();
    }

    private void initDecompPool() {
        DecompileOptions decompOpts = ProgramAnalyzer.buildDecompileOptions(program);
        for (int i = 0; i < poolSize; i++) {
            DecompInterface iface = new DecompInterface();
            iface.setOptions(decompOpts);
            iface.openProgram(program);
            decompPool.add(iface);
        }
    }

    private void closeDecompPool() {
        List<DecompInterface> drained = new ArrayList<>();
        decompPool.drainTo(drained);
        for (DecompInterface iface : drained) {
            try {
                iface.closeProgram();
                iface.dispose();
            } catch (Exception e) {
                Msg.warn(this, "Decompiler close error: " + e.getMessage());
            }
        }
    }

    static ProgramWorkspace open(Path binaryPath, Path workDir, Path cacheDir, int poolSize) throws Exception {
        return open(binaryPath, workDir, cacheDir, poolSize, ProgramAnalyzer.ExternalAssets.empty());
    }

    static ProgramWorkspace open(
            Path binaryPath,
            Path workDir,
            Path cacheDir,
            int poolSize,
            ProgramAnalyzer.ExternalAssets assets) throws Exception {
        ProgramAnalyzer.ExternalAssets effectiveAssets =
                assets == null ? ProgramAnalyzer.ExternalAssets.empty() : assets;
        Path absWork = workDir.toAbsolutePath().normalize();
        for (Path part : absWork) {
            if (part.getFileName().toString().startsWith(".")) {
                throw new IllegalArgumentException(
                        "--work-dir cannot contain '.'-prefixed path components (Ghidra forbids them): " + absWork);
            }
        }
        Files.createDirectories(absWork);
        Path projDir = absWork.resolve("ghidra-project");
        Path gpr = projDir.resolve("workspace.gpr");

        GhidraProject project = null;
        Program program = null;
        String binaryName = null;
        String sha256;
        String analysisVersion = null;
        String analysisFingerprint = null;

        if (Files.exists(gpr)) {
            project = GhidraProject.openProject(projDir.toString(), "workspace", true);
            program = openSoleProgram(project);
            try {
                sha256 = savedBinaryHash(program);
                if (binaryPath != null) requireMatchingHash(sha256File(binaryPath), sha256);
                binaryName = program.getName();
                analysisVersion = savedAnalysisVersion(program);
                analysisFingerprint = savedAnalysisFingerprint(program);
            } catch (Exception e) {
                project.close();
                throw e;
            }
        } else {
            if (Files.exists(absWork.resolve("history.sqlite"))) {
                throw new IOException("Workspace history exists without its saved Ghidra project");
            }
            if (binaryPath == null || !Files.isRegularFile(binaryPath)) {
                throw new IllegalArgumentException("Binary not found: " + binaryPath);
            }
            Path absBin = binaryPath.toAbsolutePath().normalize();
            binaryName = absBin.getFileName().toString();
            sha256 = sha256File(absBin);
            String expectedFingerprint = effectiveAssets.fingerprint();
            Path cachedProj = cacheDir != null ? cacheDir.toAbsolutePath().normalize().resolve(sha256) : null;

            boolean cacheHit = false;
            boolean replaceCache = false;
            if (cachedProj != null && Files.exists(cachedProj.resolve("workspace.gpr"))) {
                copyProjectDir(cachedProj, projDir);
                project = GhidraProject.openProject(projDir.toString(), "workspace", true);
                program = openSoleProgram(project);
                try {
                    requireMatchingHash(sha256, savedBinaryHash(program));
                } catch (IOException e) {
                    project.close();
                    throw e;
                }
                if (expectedFingerprint.equals(savedAnalysisFingerprint(program))) {
                    cacheHit = true;
                    binaryName = program.getName();
                    analysisVersion = savedAnalysisVersion(program);
                    analysisFingerprint = expectedFingerprint;
                } else {
                    project.close();
                    deleteTreeBestEffort(projDir);
                    replaceCache = true;
                }
            }
            if (!cacheHit) {
                Files.createDirectories(projDir);
                project = GhidraProject.createProject(projDir.toString(), "workspace", false);
                program = ProgramAnalyzer.importProgram(project, absBin, binaryName, effectiveAssets);
                try {
                    validateExecutableHash(program, sha256);
                } catch (IOException e) {
                    project.close();
                    throw e;
                }
                ProgramAnalyzer.analyze(project, program, effectiveAssets);
                analysisVersion = ProgramAnalyzer.ANALYSIS_VERSION;
                analysisFingerprint = expectedFingerprint;
                program.getOptions(PROJECT_OPTIONS).setString(BINARY_HASH_OPTION, sha256);
                program.getOptions(PROJECT_OPTIONS).setString(ANALYSIS_VERSION_OPTION, analysisVersion);
                program.getOptions(PROJECT_OPTIONS).setString(ANALYSIS_FINGERPRINT_OPTION, analysisFingerprint);
                project.save(program);
                if (cachedProj != null) {
                    populateCache(projDir, cachedProj, replaceCache);
                }
            }
        }

        String appVer = Application.getApplicationVersion();
        return new ProgramWorkspace(
                project,
                program,
                binaryName,
                sha256,
                appVer == null ? "unknown" : appVer,
                analysisVersion,
                analysisFingerprint,
                poolSize,
                absWork,
                projDir);
    }

    Program program() {
        return program;
    }

    String binaryName() {
        return binaryName;
    }

    String binarySha256() {
        return binarySha256;
    }

    String ghidraVersion() {
        return ghidraVersion;
    }

    String analysisVersion() {
        return analysisVersion;
    }

    String analysisFingerprint() {
        return analysisFingerprint;
    }

    <T> T withReadLock(CheckedWork<T> work) throws Exception {
        rwLock.readLock().lock();
        try {
            requireUsable();
            return work.run();
        } finally {
            rwLock.readLock().unlock();
        }
    }

    <T> T withWriteLock(CheckedWork<T> work) throws Exception {
        rwLock.writeLock().lock();
        try {
            requireUsable();
            return work.run();
        } finally {
            rwLock.writeLock().unlock();
        }
    }

    /** Work must publish its version as its final step. */
    <T> T runEdit(CheckedWork<T> work) throws Exception {
        try {
            return work.run();
        } catch (Throwable failure) {
            if (savingVersion) {
                recoveryRequired = true;
            } else {
                try {
                    project.rollback(program);
                    invalidateCache();
                } catch (Throwable rollbackFailure) {
                    recoveryRequired = true;
                    failure.addSuppressed(rollbackFailure);
                }
            }
            if (recoveryRequired && failure instanceof Exception) {
                ApiError error = new ApiError("RECOVERY_REQUIRED", "Restart the server to recover the workspace", null);
                error.initCause(failure);
                throw error;
            }
            throw failure;
        }
    }

    long savedVersion() {
        return program.getOptions(PROJECT_OPTIONS).getLong(VERSION_OPTION, UNTRACKED_VERSION);
    }

    void checkEditTransaction() {
        TransactionInfo info = program.getCurrentTransactionInfo();
        if (info == null || info.getStatus() != TransactionInfo.Status.NOT_DONE) {
            throw new ApiError("EDIT_FAILED", "No active Ghidra transaction to save", null);
        }
    }

    void saveVersion(long version) throws IOException {
        savingVersion = true;
        program.getOptions(PROJECT_OPTIONS).setString(BINARY_HASH_OPTION, binarySha256);
        program.getOptions(PROJECT_OPTIONS).setLong(VERSION_OPTION, version);
        project.save(program);
        snapshotVersion(version);
    }

    void versionPublished() {
        savingVersion = false;
    }

    boolean isSavingVersion() {
        return savingVersion;
    }

    boolean recoveryRequired() {
        return recoveryRequired;
    }

    void markRecoveryRequired() {
        recoveryRequired = true;
    }

    Path snapshotDir(long version) {
        return snapshotsDir.resolve("v" + version);
    }

    boolean hasSnapshot(long version) {
        return Files.exists(snapshotDir(version).resolve("workspace.gpr"));
    }

    void ensureSnapshot(long version) throws IOException {
        if (!hasSnapshot(version)) {
            snapshotVersion(version);
        }
    }

    void snapshotVersion(long version) throws IOException {
        Files.createDirectories(snapshotsDir);
        Path target = snapshotDir(version);
        Path tmp = snapshotsDir.resolve("tmp-v" + version + "-" + UUID.randomUUID());
        try {
            copyProjectDir(projDir, tmp);
            replaceDirectory(tmp, target);
        } catch (IOException | RuntimeException ex) {
            deleteTreeBestEffort(tmp);
            throw ex;
        }
    }

    RestoreGuard restoreSnapshot(long targetVersion) throws IOException {
        if (!hasSnapshot(targetVersion)) {
            throw new ApiError("REVERT_UNAVAILABLE", "No snapshot available for version " + targetVersion, null);
        }
        Path staging = workDir.resolve("restore-tmp-" + UUID.randomUUID());
        Path backup = workDir.resolve("prev-tmp-" + UUID.randomUUID());
        try {
            copyProjectDir(snapshotDir(targetVersion), staging);
        } catch (IOException | RuntimeException ex) {
            deleteTreeBestEffort(staging);
            throw ex;
        }
        boolean swapped = false;
        GhidraProject reopened = null;
        try {
            closeDecompPool();
            decompileCache.clear();
            project.close();
            moveDir(projDir, backup);
            moveDir(staging, projDir);
            swapped = true;
            reopened = GhidraProject.openProject(projDir.toString(), "workspace", true);
            Program reopenedProg = openSoleProgram(reopened);
            this.project = reopened;
            this.program = reopenedProg;
            initDecompPool();
            return new RestoreGuard(this, backup);
        } catch (Exception ex) {
            if (reopened != null && reopened != this.project) {
                try {
                    reopened.close();
                } catch (Exception suppressed) {
                    ex.addSuppressed(suppressed);
                }
            }
            deleteTreeBestEffort(staging);
            if (swapped) {
                RestoreGuard guard = new RestoreGuard(this, backup);
                guard.rollbackRestore();
            } else {
                try {
                    this.project = GhidraProject.openProject(projDir.toString(), "workspace", true);
                    this.program = openSoleProgram(this.project);
                    initDecompPool();
                } catch (Exception recoverEx) {
                    recoveryRequired = true;
                    ex.addSuppressed(recoverEx);
                }
            }
            if (ex instanceof IOException ioe) throw ioe;
            if (ex instanceof RuntimeException re) throw re;
            throw new IOException("Failed to restore snapshot v" + targetVersion, ex);
        }
    }

    private void requireUsable() {
        if (recoveryRequired) {
            throw new ApiError("RECOVERY_REQUIRED", "Restart the server to recover the workspace", null);
        }
    }

    Address parseAddress(String raw) {
        if (raw == null || raw.isBlank()) return null;
        String text = raw.trim();
        Address direct = program.getAddressFactory().getAddress(text);
        if (direct != null) return direct;
        String hex = (text.startsWith("0x") || text.startsWith("0X")) ? text.substring(2) : text;
        Address stripped = program.getAddressFactory().getAddress(hex);
        if (stripped != null) return stripped;
        try {
            long offset = Long.parseUnsignedLong(hex, 16);
            AddressSpace space = program.getAddressFactory().getDefaultAddressSpace();
            return space.getAddress(offset);
        } catch (RuntimeException ignored) {
            return null;
        }
    }

    static boolean hasExplicitAddressPrefix(String target) {
        String trimmed = target == null ? "" : target.trim();
        return trimmed.startsWith("0x") || trimmed.startsWith("0X") || trimmed.contains(":");
    }

    Function resolveFunctionByNameOrNull(String target) {
        if (target == null || target.isBlank()) return null;
        String trimmed = target.trim();
        List<Function> exactMatches = new ArrayList<>();
        FunctionIterator it = program.getFunctionManager().getFunctions(true);
        while (it.hasNext()) {
            Function fn = it.next();
            if (fn.getName().equals(trimmed)) exactMatches.add(fn);
        }
        return exactMatches.size() == 1 ? exactMatches.getFirst() : null;
    }

    Function resolveFunction(String target) {
        if (target == null || target.isBlank()) {
            throw new ApiError("INVALID_ARGUMENT", "target must be a non-empty address or function name", null);
        }
        String trimmed = target.trim();
        Address addr = parseAddress(trimmed);
        if (addr != null) {
            Function exact = program.getFunctionManager().getFunctionAt(addr);
            if (exact != null) return exact;
            if (!hasExplicitAddressPrefix(trimmed)) {
                Function byName = resolveFunctionByNameOrNull(trimmed);
                if (byName != null) return byName;
            }
            Function containing = program.getFunctionManager().getFunctionContaining(addr);
            if (containing != null) return containing;
        }
        List<Function> exactMatches = new ArrayList<>();
        List<Function> ciMatches = new ArrayList<>();
        FunctionIterator it = program.getFunctionManager().getFunctions(true);
        while (it.hasNext()) {
            Function fn = it.next();
            if (fn.getName().equals(trimmed)) exactMatches.add(fn);
            else if (fn.getName().equalsIgnoreCase(trimmed)) ciMatches.add(fn);
        }
        List<Function> matches = !exactMatches.isEmpty() ? exactMatches : ciMatches;
        if (matches.size() == 1) return matches.getFirst();
        if (matches.size() > 1) {
            List<String> addrs = matches.stream().limit(5).map(f -> f.getEntryPoint().toString()).toList();
            throw new ApiError("AMBIGUOUS_TARGET",
                    "Multiple functions named '" + trimmed + "'; pass entry address instead: " + addrs, null);
        }
        throw new ApiError("FUNCTION_NOT_FOUND", "Function not found: " + trimmed, null);
    }

    CachedDecompile decompileCached(Function fn, int timeoutSeconds) throws InterruptedException {
        return decompileCached(fn, timeoutSeconds, null);
    }

    CachedDecompile decompileCached(Function fn, int timeoutSeconds, Long deadline) throws InterruptedException {
        String key = fn.getEntryPoint().toString();
        CachedDecompile cached = decompileCache.get(key);
        if (cached != null) return cached;

        LiveDecompile live;
        if (deadline == null) {
            live = decompileFresh(fn, timeoutSeconds);
        } else {
            long remaining = deadline - System.nanoTime();
            if (remaining <= 0) return null;
            DecompInterface iface = decompPool.poll(remaining, TimeUnit.NANOSECONDS);
            if (iface == null) return null;
            remaining = deadline - System.nanoTime();
            if (remaining <= 0) {
                decompPool.add(iface);
                return null;
            }
            var monitor = TimeoutTaskMonitor.timeoutIn(Math.max(1, TimeUnit.NANOSECONDS.toMillis(remaining)), TimeUnit.MILLISECONDS);
            try {
                live = decompileUsing(iface, fn, timeoutSeconds, monitor);
                if (monitor.didTimeout() && !"complete".equals(live.status())) return null;
            } finally {
                monitor.cancel();
            }
        }
        List<Map<String, Object>> vars = extractVariables(fn, live.highFunction());
        List<Map<String, Object>> globals = extractReferencedGlobals(fn);
        CachedDecompile result = new CachedDecompile(live.status(), live.code(), live.error(), vars, globals);
        if ("complete".equals(live.status())) {
            if (decompileCache.size() >= MAX_DECOMPILE_CACHE_ENTRIES) decompileCache.clear();
            decompileCache.put(key, result);
        }
        return result;
    }

    LiveDecompile decompileFresh(Function fn, int timeoutSeconds) throws InterruptedException {
        return decompileUsing(decompPool.take(), fn, timeoutSeconds, TaskMonitor.DUMMY);
    }

    DetailedDecompile decompileDetailed(Function fn, int timeoutSeconds, String simplificationStyle)
            throws InterruptedException {
        boolean customStyle = simplificationStyle != null && !"decompile".equals(simplificationStyle);
        DecompInterface iface = decompPool.take();
        boolean resetFailed = false;
        try {
            if (customStyle && !iface.setSimplificationStyle(simplificationStyle)) {
                throw new ApiError("INVALID_ARGUMENT",
                        "Unsupported simplification_style: " + simplificationStyle, null);
            }
            DecompileResults res = iface.decompileFunction(fn, timeoutSeconds, TaskMonitor.DUMMY);
            if (res == null) {
                return new DetailedDecompile("failed", "", "Decompiler returned no result",
                        null, null, List.of(), extractReferencedGlobals(fn));
            }
            if (res.isTimedOut()) {
                return new DetailedDecompile("timed_out", "", res.getErrorMessage(),
                        null, null, List.of(), extractReferencedGlobals(fn));
            }
            if (!res.decompileCompleted() || (!customStyle && res.getDecompiledFunction() == null)) {
                return new DetailedDecompile("failed", "", res.getErrorMessage(),
                        res.getHighFunction(), res.getCCodeMarkup(), List.of(), extractReferencedGlobals(fn));
            }
            HighFunction hf = res.getHighFunction();
            List<Map<String, Object>> vars = extractVariables(fn, hf);
            List<Map<String, Object>> globals = extractReferencedGlobals(fn);
            String cCode = res.getDecompiledFunction() != null ? res.getDecompiledFunction().getC() : "";
            return new DetailedDecompile(
                    "complete",
                    cCode,
                    null,
                    hf,
                    res.getCCodeMarkup(),
                    vars,
                    globals);
        } finally {
            if (customStyle) {
                try {
                    if (!iface.setSimplificationStyle("decompile")) {
                        resetFailed = true;
                    }
                    iface.flushCache();
                } catch (Exception e) {
                    resetFailed = true;
                    Msg.warn(this, "Failed to reset decompiler simplification style: " + e.getMessage());
                }
            }
            if (resetFailed) {
                try {
                    iface.closeProgram();
                    iface.dispose();
                } catch (Exception ignored) {
                }
                DecompInterface fresh = new DecompInterface();
                fresh.setOptions(ProgramAnalyzer.buildDecompileOptions(program));
                fresh.openProgram(program);
                decompPool.add(fresh);
            } else {
                decompPool.add(iface);
            }
        }
    }

    private LiveDecompile decompileUsing(DecompInterface iface, Function fn, int timeoutSeconds, TaskMonitor monitor) {
        try {
            DecompileResults res = iface.decompileFunction(fn, timeoutSeconds, monitor);
            if (res == null) {
                return new LiveDecompile("failed", "", "Decompiler returned no result", null);
            }
            if (res.isTimedOut()) {
                return new LiveDecompile("timed_out", "", res.getErrorMessage(), null);
            }
            if (!res.decompileCompleted() || res.getDecompiledFunction() == null) {
                return new LiveDecompile("failed", "", res.getErrorMessage(), null);
            }
            return new LiveDecompile("complete", res.getDecompiledFunction().getC(), null, res.getHighFunction());
        } finally {
            decompPool.add(iface);
        }
    }

    List<Map<String, Object>> extractVariables(Function fn, HighFunction hf) {
        List<Map<String, Object>> vars = new ArrayList<>();
        Set<Long> seenSymbolIds = new HashSet<>();
        Set<String> seenNames = new HashSet<>();

        if (hf != null && hf.getLocalSymbolMap() != null) {
            Iterator<HighSymbol> it = hf.getLocalSymbolMap().getSymbols();
            while (it.hasNext()) {
                HighSymbol hs = it.next();
                if (hs.isGlobal()) continue;
                var sym = hs.getSymbol();
                if (sym != null) seenSymbolIds.add(sym.getID());
                seenNames.add(hs.getName());
                Map<String, Object> row = new LinkedHashMap<>();
                row.put("name", hs.getName());
                row.put("data_type", hs.getDataType().getDisplayName());
                row.put("data_type_path", hs.getDataType().getPathName());
                row.put("storage", hs.getStorage() == null ? "" : hs.getStorage().toString());
                row.put("kind", hs.isParameter() ? "parameter" : "local");
                Variable dbVar = findDbVar(fn, hs);
                row.put("comment", dbVar != null && dbVar.getComment() != null ? dbVar.getComment() : "");
                row.put("source", dbVar != null ? "db" : "high");
                vars.add(row);
            }
        }

        for (Variable dbVar : fn.getAllVariables()) {
            var sym = dbVar.getSymbol();
            if ((sym != null && seenSymbolIds.contains(sym.getID())) || seenNames.contains(dbVar.getName())) continue;
            Map<String, Object> row = new LinkedHashMap<>();
            row.put("name", dbVar.getName());
            row.put("data_type", dbVar.getDataType().getDisplayName());
            row.put("data_type_path", dbVar.getDataType().getPathName());
            row.put("storage", dbVar.getVariableStorage().toString());
            row.put("kind", dbVar instanceof Parameter ? "parameter" : "local");
            row.put("comment", dbVar.getComment() == null ? "" : dbVar.getComment());
            row.put("source", "db");
            vars.add(row);
        }
        return vars;
    }

    private static Variable findDbVar(Function fn, HighSymbol hs) {
        var sym = hs.getSymbol();
        if (sym == null) return null;
        long targetId = sym.getID();
        for (Variable v : fn.getAllVariables()) {
            if (v.getSymbol() != null && v.getSymbol().getID() == targetId) return v;
        }
        return null;
    }

    List<Map<String, Object>> extractReferencedGlobals(Function fn) {
        Map<Long, Symbol> symbolsById = new TreeMap<>();
        Map<Long, Data> dataById = new TreeMap<>();
        InstructionIterator instructions = program.getListing().getInstructions(fn.getBody(), true);
        while (instructions.hasNext()) {
            var instr = instructions.next();
            for (Reference ref : program.getReferenceManager().getReferencesFrom(instr.getAddress())) {
                if (!ref.getReferenceType().isData()) continue;
                Data data = program.getListing().getDefinedDataContaining(ref.getToAddress());
                if (data == null) continue;
                Symbol sym = program.getSymbolTable().getPrimarySymbol(data.getAddress());
                if (sym == null || !sym.isGlobal() || sym.getSymbolType() == SymbolType.FUNCTION) continue;
                symbolsById.putIfAbsent(sym.getID(), sym);
                dataById.putIfAbsent(sym.getID(), data);
            }
        }
        List<Map<String, Object>> out = new ArrayList<>(symbolsById.size());
        for (Map.Entry<Long, Symbol> entry : symbolsById.entrySet()) {
            Symbol sym = entry.getValue();
            Data data = dataById.get(entry.getKey());
            Map<String, Object> row = new LinkedHashMap<>();
            row.put("name", sym.getName());
            row.put("address", data.getAddress().toString());
            row.put("data_type", data.getDataType().getDisplayName());
            row.put("data_type_path", data.getDataType().getPathName());
            row.put("size", data.getLength());
            String eol = data.getComment(CommentType.EOL);
            row.put("comment", eol == null ? "" : eol);
            out.add(row);
        }
        return out;
    }

    /** Must be called under writeLock so no concurrent reader holds a decompiler from the pool. */
    void invalidateCache() {
        decompileCache.clear();
        for (DecompInterface iface : decompPool) {
            iface.flushCache();
        }
    }

    @Override
    public void close() {
        rwLock.writeLock().lock();
        try {
            decompileCache.clear();
            closeDecompPool();
            try {
                project.close();
            } catch (Exception e) {
                Msg.warn(this, "Project close error: " + e.getMessage());
            }
        } finally {
            rwLock.writeLock().unlock();
        }
    }

    private static Program openSoleProgram(GhidraProject project) throws IOException {
        DomainFile[] files = project.getRootFolder().getFiles();
        if (files == null || files.length == 0) {
            project.close();
            throw new IOException("Ghidra project contains no program");
        }
        Program p = project.openProgram("/", files[0].getName(), false);
        if (p == null) {
            project.close();
            throw new IOException("Could not open program " + files[0].getName());
        }
        return p;
    }

    private static String savedBinaryHash(Program program) throws IOException {
        String recorded = program.getOptions(PROJECT_OPTIONS).getString(BINARY_HASH_OPTION, program.getExecutableSHA256());
        if (recorded == null || recorded.isBlank()) return "unknown";
        validateExecutableHash(program, recorded);
        return recorded.toLowerCase(java.util.Locale.ROOT);
    }

    private static String savedAnalysisVersion(Program program) {
        String recorded = program.getOptions(PROJECT_OPTIONS).getString(ANALYSIS_VERSION_OPTION, LEGACY_ANALYSIS_VERSION);
        return (recorded == null || recorded.isBlank()) ? LEGACY_ANALYSIS_VERSION : recorded;
    }

    private static String savedAnalysisFingerprint(Program program) {
        String recorded = program.getOptions(PROJECT_OPTIONS).getString(ANALYSIS_FINGERPRINT_OPTION, "");
        return recorded == null ? "" : recorded;
    }

    private static void validateExecutableHash(Program program, String hash) throws IOException {
        String executableHash = program.getExecutableSHA256();
        if (executableHash != null && executableHash.matches("[0-9a-fA-F]{64}")) {
            requireMatchingHash(hash, executableHash);
        }
    }

    private static void requireMatchingHash(String requested, String saved) throws IOException {
        if (!requested.equalsIgnoreCase(saved)) {
            throw new IOException("Binary does not match the saved workspace. Use a different work directory.");
        }
    }

    static String sha256File(Path file) throws Exception {
        MessageDigest md = MessageDigest.getInstance("SHA-256");
        byte[] buf = new byte[65536];
        try (InputStream in = Files.newInputStream(file)) {
            int n;
            while ((n = in.read(buf)) > 0) md.update(buf, 0, n);
        }
        return HexFormat.of().formatHex(md.digest());
    }

    private static void populateCache(Path projDir, Path cachedProj, boolean replaceExisting) {
        try {
            if (!replaceExisting && Files.exists(cachedProj)) return;
            Path cacheParent = cachedProj.getParent();
            if (cacheParent != null) Files.createDirectories(cacheParent);
            Path tmp = cachedProj.resolveSibling(".tmp-" + UUID.randomUUID());
            copyProjectDir(projDir, tmp);
            if (replaceExisting && Files.exists(cachedProj)) {
                Path stale = cachedProj.resolveSibling(".stale-" + UUID.randomUUID());
                try {
                    Files.move(cachedProj, stale, StandardCopyOption.ATOMIC_MOVE);
                } catch (Exception ignored) {
                    try {
                        Files.move(cachedProj, stale);
                    } catch (Exception ignored2) {
                        deleteTreeBestEffort(cachedProj);
                    }
                }
                if (Files.exists(stale)) {
                    deleteTreeBestEffort(stale);
                }
            }
            try {
                Files.move(tmp, cachedProj, StandardCopyOption.ATOMIC_MOVE);
            } catch (Exception ignored) {
                if (!Files.exists(cachedProj)) {
                    try {
                        Files.move(tmp, cachedProj);
                    } catch (Exception ignored2) {
                        deleteTreeBestEffort(tmp);
                    }
                } else {
                    deleteTreeBestEffort(tmp);
                }
            }
        } catch (Exception e) {
            Msg.warn(ProgramWorkspace.class, "Could not populate analysis cache: " + e.getMessage());
        }
    }

    private static void replaceDirectory(Path src, Path target) throws IOException {
        Path stale = null;
        if (Files.exists(target)) {
            stale = target.resolveSibling("stale-" + target.getFileName() + "-" + UUID.randomUUID());
            moveDir(target, stale);
        }
        try {
            moveDir(src, target);
        } catch (IOException | RuntimeException ex) {
            if (stale != null && !Files.exists(target) && Files.exists(stale)) {
                try {
                    moveDir(stale, target);
                } catch (IOException suppressed) {
                    ex.addSuppressed(suppressed);
                }
            }
            throw ex;
        }
        if (stale != null && Files.exists(stale)) {
            deleteTreeBestEffort(stale);
        }
    }

    private static void moveDir(Path src, Path dst) throws IOException {
        try {
            Files.move(src, dst, StandardCopyOption.ATOMIC_MOVE);
        } catch (IOException ignored) {
            Files.move(src, dst);
        }
    }

    private static void copyProjectDir(Path src, Path dst) throws IOException {
        try (var stream = Files.walk(src)) {
            List<Path> paths = stream.sorted(Comparator.naturalOrder()).toList();
            for (Path p : paths) {
                String name = p.getFileName().toString();
                if (name.endsWith(".lock") || name.endsWith(".lock~")) continue;
                Path target = dst.resolve(src.relativize(p));
                if (Files.isDirectory(p)) Files.createDirectories(target);
                else Files.copy(p, target, StandardCopyOption.REPLACE_EXISTING);
            }
        }
    }

    private static void deleteTreeBestEffort(Path dir) {
        try (var stream = Files.walk(dir)) {
            stream.sorted(Comparator.reverseOrder()).forEach(p -> {
                try { Files.deleteIfExists(p); } catch (IOException ignored) {}
            });
        } catch (IOException ignored) {}
    }
}

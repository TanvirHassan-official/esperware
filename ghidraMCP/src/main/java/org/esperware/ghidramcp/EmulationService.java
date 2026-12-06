package org.esperware.ghidramcp;

import ghidra.app.emulator.EmulatorHelper;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressRange;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.address.AddressSpace;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Program;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.util.task.TaskMonitor;
import java.math.BigInteger;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.HexFormat;
import java.util.LinkedHashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;

/** Bounded, read-only P-code snippet emulator backed by Ghidra's EmulatorHelper. */
@SuppressWarnings("removal")
final class EmulationService {
    private static final int DEFAULT_MAX_STEPS = 1000;
    private static final int HARD_MAX_STEPS = 50_000;
    private static final int MAX_MEMORY_WRITES = 32;
    private static final int MAX_MEMORY_READS = 16;
    private static final int MAX_READ_SIZE = 4096;
    private static final int MAX_TRACKED_RANGES = 64;
    private static final int TRACKED_RANGE_PREVIEW_BYTES = 256;

    private static final List<String> X86_64_REGS = List.of(
            "RAX", "RBX", "RCX", "RDX", "RSI", "RDI", "RBP", "RSP",
            "R8", "R9", "R10", "R11", "R12", "R13", "R14", "R15", "RIP");
    private static final List<String> X86_32_REGS = List.of(
            "EAX", "EBX", "ECX", "EDX", "ESI", "EDI", "EBP", "ESP", "EIP");

    private EmulationService() {}

    private record MemoryWriteSpec(String addrSpec, byte[] bytes) {}

    private record MemoryReadSpec(String addrSpec, int size) {}

    static Map<String, Object> emulateSnippet(ProgramWorkspace ws, VersionStore store, Map<String, Object> args)
            throws Exception {
        String startSpec = ApiError.reqStr(args, "start_address");
        int maxSteps = ApiError.optInt(args, "max_steps", DEFAULT_MAX_STEPS, 1, HARD_MAX_STEPS);
        List<String> stopSpecs = parseStringList(args == null ? null : args.get("stop_addresses"), "stop_addresses", 32);
        Map<String, BigInteger> initRegs = parseRegisterMap(args == null ? null : args.get("registers"));
        List<MemoryWriteSpec> memWrites = parseMemoryWrites(args == null ? null : args.get("memory_writes"));
        List<MemoryReadSpec> memReads = parseMemoryReads(args == null ? null : args.get("memory_reads"));
        List<String> readRegNames = parseStringList(args == null ? null : args.get("read_registers"), "read_registers", 64);

        return ws.withReadLock(() -> {
            Program p = ws.program();
            Address startAddr = resolveStartAddress(ws, p, startSpec);
            Set<Address> stopAddrs = new LinkedHashSet<>();
            for (String stopSpec : stopSpecs) {
                Address stopAddr = ws.parseAddress(stopSpec);
                if (stopAddr == null) {
                    throw new ApiError("INVALID_ARGUMENT", "Invalid stop_address: " + stopSpec, null);
                }
                stopAddrs.add(stopAddr);
            }

            EmulatorHelper emu = new EmulatorHelper(p);
            try {
                int ptrSize = Math.max(4, Math.min(8, p.getDefaultPointerSize()));
                AddressSpace defaultSpace = p.getAddressFactory().getDefaultAddressSpace();
                long defaultSpOffset = ptrSize >= 8 ? 0x00007fff0000f000L : 0x7fff0000L;
                long sentinelOffset = ptrSize >= 8 ? 0x0000deadbeef0000L : 0xdeadbeefL;
                Address sentinelAddr = defaultSpace.getAddress(sentinelOffset);

                Register spReg = emu.getStackPointerRegister();
                if (spReg != null) {
                    emu.writeRegister(spReg, defaultSpOffset);
                }

                List<String> writtenRegNames = new ArrayList<>();
                for (Map.Entry<String, BigInteger> entry : initRegs.entrySet()) {
                    Register reg = resolveRegister(p, entry.getKey());
                    if (reg == null) {
                        throw new ApiError("INVALID_ARGUMENT", "Unknown register: " + entry.getKey(), null);
                    }
                    emu.writeRegister(reg, entry.getValue());
                    writtenRegNames.add(reg.getName());
                }

                AddressSet preWrittenMem = new AddressSet();
                for (MemoryWriteSpec spec : memWrites) {
                    Address addr = ws.parseAddress(spec.addrSpec());
                    if (addr == null) {
                        throw new ApiError("INVALID_ARGUMENT", "Invalid memory write address: " + spec.addrSpec(), null);
                    }
                    if (spec.bytes().length > 0) {
                        emu.writeMemory(addr, spec.bytes());
                        preWrittenMem.addRange(addr, addr.add(spec.bytes().length - 1L));
                    }
                }

                if (spReg != null) {
                    long curSp = emu.readRegister(spReg).longValue();
                    Address spAddr = defaultSpace.getAddress(curSp);
                    if (!preWrittenMem.contains(spAddr)) {
                        emu.writeStackValue(0, ptrSize, sentinelOffset);
                    }
                }

                Register pcReg = emu.getPCRegister();
                if (pcReg == null) {
                    throw new ApiError("EDIT_FAILED", "Target architecture has no PC register", null);
                }
                emu.writeRegister(pcReg, startAddr.getOffsetAsBigInteger());
                emu.enableMemoryWriteTracking(true);

                int steps = 0;
                String stopReason = "max_steps";
                String lastError = null;
                while (steps < maxSteps) {
                    Address pc = emu.getExecutionAddress();
                    if (pc == null) {
                        stopReason = "error";
                        lastError = "Null execution address";
                        break;
                    }
                    if (pc.equals(sentinelAddr)) {
                        stopReason = "returned";
                        break;
                    }
                    if (stopAddrs.contains(pc)) {
                        stopReason = "breakpoint";
                        break;
                    }
                    MemoryBlock blk = p.getMemory().getBlock(pc);
                    if ((blk == null || blk.isExternalBlock() || !blk.isInitialized()) && !preWrittenMem.contains(pc)) {
                        stopReason = "unmapped_or_external";
                        break;
                    }
                    boolean ok = emu.step(TaskMonitor.DUMMY);
                    steps++;
                    if (!ok) {
                        stopReason = "error";
                        lastError = emu.getLastError();
                        break;
                    }
                }

                Address finalPc = emu.getExecutionAddress();
                if ("max_steps".equals(stopReason) && finalPc != null) {
                    if (finalPc.equals(sentinelAddr)) {
                        stopReason = "returned";
                    } else if (stopAddrs.contains(finalPc)) {
                        stopReason = "breakpoint";
                    }
                }

                Map<String, String> outRegs = collectRegisters(p, emu, readRegNames, writtenRegNames);
                List<Map<String, Object>> outReads = collectMemoryReads(ws, emu, memReads);
                List<Map<String, Object>> trackedWrites = collectTrackedWrites(emu);

                Map<String, Object> out = new LinkedHashMap<>();
                out.put("ok", true);
                out.put("version", store.currentVersion());
                out.put("start_address", startAddr.toString());
                out.put("final_pc", finalPc == null ? "" : finalPc.toString());
                out.put("stop_reason", stopReason);
                out.put("steps_executed", steps);
                if (lastError != null && !lastError.isBlank()) {
                    out.put("last_error", lastError);
                }
                out.put("registers", outRegs);
                if (!outReads.isEmpty()) {
                    out.put("memory_reads", outReads);
                }
                out.put("tracked_writes", trackedWrites);
                return out;
            } finally {
                emu.dispose();
            }
        });
    }

    private static Address resolveStartAddress(ProgramWorkspace ws, Program p, String spec) {
        if (!ProgramWorkspace.hasExplicitAddressPrefix(spec)) {
            Function byName = ws.resolveFunctionByNameOrNull(spec);
            if (byName != null) return byName.getEntryPoint();
        }
        Address addr = ws.parseAddress(spec);
        if (addr != null) {
            Function exact = p.getFunctionManager().getFunctionAt(addr);
            if (exact != null) return exact.getEntryPoint();
            return addr;
        }
        return ws.resolveFunction(spec).getEntryPoint();
    }

    private static Register resolveRegister(Program p, String name) {
        if (name == null || name.isBlank()) return null;
        String trimmed = name.trim();
        Register exact = p.getRegister(trimmed);
        if (exact != null) return exact;
        return p.getRegister(trimmed.toUpperCase(Locale.ROOT));
    }

    private static Map<String, String> collectRegisters(
            Program p, EmulatorHelper emu, List<String> requested, List<String> writtenRegs) {
        Set<String> names = new LinkedHashSet<>();
        if (!requested.isEmpty()) {
            for (String r : requested) {
                Register reg = resolveRegister(p, r);
                if (reg == null) {
                    throw new ApiError("INVALID_ARGUMENT", "Unknown register in read_registers: " + r, null);
                }
                names.add(reg.getName());
            }
        } else {
            String lang = p.getLanguageID().getIdAsString();
            if (lang.startsWith("x86:LE:64")) {
                names.addAll(X86_64_REGS);
            } else if (lang.startsWith("x86:LE:32")) {
                names.addAll(X86_32_REGS);
            } else {
                if (emu.getPCRegister() != null) names.add(emu.getPCRegister().getName());
                if (emu.getStackPointerRegister() != null) names.add(emu.getStackPointerRegister().getName());
            }
            names.addAll(writtenRegs);
        }
        Map<String, String> out = new LinkedHashMap<>();
        for (String name : names) {
            Register reg = p.getRegister(name);
            if (reg == null) continue;
            BigInteger val = emu.readRegister(reg);
            out.put(reg.getName(), "0x" + val.toString(16));
        }
        return out;
    }

    private static List<Map<String, Object>> collectMemoryReads(
            ProgramWorkspace ws, EmulatorHelper emu, List<MemoryReadSpec> specs) {
        if (specs.isEmpty()) return List.of();
        List<Map<String, Object>> out = new ArrayList<>(specs.size());
        for (MemoryReadSpec spec : specs) {
            Address addr = ws.parseAddress(spec.addrSpec());
            if (addr == null) {
                throw new ApiError("INVALID_ARGUMENT", "Invalid memory read address: " + spec.addrSpec(), null);
            }
            byte[] raw = emu.readMemory(addr, spec.size());
            byte[] data = raw == null ? new byte[0] : raw;
            Map<String, Object> row = new LinkedHashMap<>();
            row.put("address", addr.toString());
            row.put("size", data.length);
            row.put("hex", HexFormat.ofDelimiter(" ").formatHex(data));
            if (isLikelyAscii(data)) {
                row.put("utf8", new String(data, StandardCharsets.UTF_8));
            }
            out.add(row);
        }
        return out;
    }

    private static List<Map<String, Object>> collectTrackedWrites(EmulatorHelper emu) {
        var tracked = emu.getTrackedMemoryWriteSet();
        if (tracked == null || tracked.isEmpty()) return List.of();
        List<Map<String, Object>> out = new ArrayList<>();
        for (AddressRange range : tracked.getAddressRanges()) {
            if (!range.getAddressSpace().isLoadedMemorySpace()) continue;
            if (out.size() >= MAX_TRACKED_RANGES) break;
            long len = range.getLength();
            int previewLen = (int) Math.min(len, TRACKED_RANGE_PREVIEW_BYTES);
            byte[] raw = emu.readMemory(range.getMinAddress(), previewLen);
            byte[] bytes = raw == null ? new byte[0] : raw;
            Map<String, Object> row = new LinkedHashMap<>();
            row.put("start", range.getMinAddress().toString());
            row.put("end", range.getMaxAddress().toString());
            row.put("size", len);
            row.put("hex", HexFormat.ofDelimiter(" ").formatHex(bytes));
            if (len > previewLen) row.put("truncated", true);
            out.add(row);
        }
        return out;
    }

    private static boolean isLikelyAscii(byte[] data) {
        if (data.length == 0) return false;
        int printable = 0;
        for (byte b : data) {
            int c = b & 0xff;
            if (c == 0) continue;
            if ((c >= 0x20 && c <= 0x7e) || c == '\n' || c == '\r' || c == '\t') {
                printable++;
            } else {
                return false;
            }
        }
        return printable > 0;
    }

    private static List<String> parseStringList(Object raw, String key, int max) {
        if (raw == null) return List.of();
        if (!(raw instanceof List<?> list)) {
            throw new ApiError("INVALID_ARGUMENT", key + " must be an array of strings", null);
        }
        if (list.size() > max) {
            throw new ApiError("INVALID_ARGUMENT", key + " exceeds max " + max + " items", null);
        }
        List<String> out = new ArrayList<>(list.size());
        for (Object item : list) {
            if (!(item instanceof String s) || s.isBlank()) {
                throw new ApiError("INVALID_ARGUMENT", key + " elements must be non-empty strings", null);
            }
            out.add(s.trim());
        }
        return out;
    }

    private static Map<String, BigInteger> parseRegisterMap(Object raw) {
        if (raw == null) return Map.of();
        if (!(raw instanceof Map<?, ?> map)) {
            throw new ApiError("INVALID_ARGUMENT", "registers must be an object mapping register names to values", null);
        }
        if (map.size() > 64) {
            throw new ApiError("INVALID_ARGUMENT", "registers exceeds max 64 entries", null);
        }
        Map<String, BigInteger> out = new LinkedHashMap<>();
        for (Map.Entry<?, ?> entry : map.entrySet()) {
            if (!(entry.getKey() instanceof String name) || name.isBlank()) {
                throw new ApiError("INVALID_ARGUMENT", "Register names must be non-empty strings", null);
            }
            out.put(name.trim(), parseBigIntValue(entry.getValue(), "registers." + name));
        }
        return out;
    }

    private static BigInteger parseBigIntValue(Object raw, String label) {
        if (raw instanceof Number n) {
            double d = n.doubleValue();
            if (!Double.isFinite(d) || Math.rint(d) != d) {
                throw new ApiError("INVALID_ARGUMENT", label + " must be an integer", null);
            }
            if (raw instanceof BigInteger bi) return bi;
            if (raw instanceof Long || raw instanceof Integer || raw instanceof Short || raw instanceof Byte) {
                return BigInteger.valueOf(n.longValue());
            }
            return BigInteger.valueOf(Math.round(d));
        }
        if (raw instanceof String s && !s.isBlank()) {
            String text = s.trim();
            try {
                if (text.startsWith("0x") || text.startsWith("0X")) {
                    return new BigInteger(text.substring(2), 16);
                }
                if (text.startsWith("-0x") || text.startsWith("-0X")) {
                    return new BigInteger("-" + text.substring(3), 16);
                }
                return new BigInteger(text, 10);
            } catch (NumberFormatException ex) {
                throw new ApiError("INVALID_ARGUMENT", label + " has invalid integer: " + text, null);
            }
        }
        throw new ApiError("INVALID_ARGUMENT", label + " must be an integer or hex string", null);
    }

    private static List<MemoryWriteSpec> parseMemoryWrites(Object raw) {
        if (raw == null) return List.of();
        if (!(raw instanceof List<?> list)) {
            throw new ApiError("INVALID_ARGUMENT", "memory_writes must be an array", null);
        }
        if (list.size() > MAX_MEMORY_WRITES) {
            throw new ApiError("INVALID_ARGUMENT", "memory_writes exceeds max " + MAX_MEMORY_WRITES + " entries", null);
        }
        List<MemoryWriteSpec> out = new ArrayList<>(list.size());
        for (Object item : list) {
            if (!(item instanceof Map<?, ?> m)) {
                throw new ApiError("INVALID_ARGUMENT", "memory_writes items must be objects", null);
            }
            Object addrObj = m.get("address");
            Object hexObj = m.get("hex");
            if (!(addrObj instanceof String addrStr) || addrStr.isBlank()) {
                throw new ApiError("INVALID_ARGUMENT", "memory_writes[].address must be a non-empty string", null);
            }
            if (!(hexObj instanceof String hexStr)) {
                throw new ApiError("INVALID_ARGUMENT", "memory_writes[].hex must be a hex string", null);
            }
            String compact = hexStr.replaceAll("\\s+", "");
            if (compact.length() % 2 != 0 || compact.length() > MAX_READ_SIZE * 2) {
                throw new ApiError("INVALID_ARGUMENT",
                        "memory_writes[].hex must have an even number of hex digits up to 4096 bytes", null);
            }
            byte[] bytes;
            try {
                bytes = HexFormat.of().parseHex(compact);
            } catch (IllegalArgumentException ex) {
                throw new ApiError("INVALID_ARGUMENT", "Invalid hex in memory_writes: " + ex.getMessage(), null);
            }
            out.add(new MemoryWriteSpec(addrStr.trim(), bytes));
        }
        return out;
    }

    private static List<MemoryReadSpec> parseMemoryReads(Object raw) {
        if (raw == null) return List.of();
        if (!(raw instanceof List<?> list)) {
            throw new ApiError("INVALID_ARGUMENT", "memory_reads must be an array", null);
        }
        if (list.size() > MAX_MEMORY_READS) {
            throw new ApiError("INVALID_ARGUMENT", "memory_reads exceeds max " + MAX_MEMORY_READS + " entries", null);
        }
        List<MemoryReadSpec> out = new ArrayList<>(list.size());
        for (Object item : list) {
            if (!(item instanceof Map<?, ?> m)) {
                throw new ApiError("INVALID_ARGUMENT", "memory_reads items must be objects", null);
            }
            Object addrObj = m.get("address");
            if (!(addrObj instanceof String addrStr) || addrStr.isBlank()) {
                throw new ApiError("INVALID_ARGUMENT", "memory_reads[].address must be a non-empty string", null);
            }
            @SuppressWarnings("unchecked")
            Map<String, Object> typed = (Map<String, Object>) m;
            int size = ApiError.optInt(typed, "size", 64, 1, MAX_READ_SIZE);
            out.add(new MemoryReadSpec(addrStr.trim(), size));
        }
        return out;
    }
}

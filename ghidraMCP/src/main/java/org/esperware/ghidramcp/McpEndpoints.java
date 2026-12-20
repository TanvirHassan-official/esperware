package org.esperware.ghidramcp;

import com.google.gson.Gson;
import com.google.gson.GsonBuilder;
import io.modelcontextprotocol.json.McpJsonDefaults;
import io.modelcontextprotocol.server.McpServer;
import io.modelcontextprotocol.server.McpServerFeatures.SyncToolSpecification;
import io.modelcontextprotocol.server.McpSyncServer;
import io.modelcontextprotocol.server.McpSyncServerExchange;
import io.modelcontextprotocol.server.transport.HttpServletStreamableServerTransportProvider;
import io.modelcontextprotocol.spec.McpSchema;
import java.time.Duration;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.function.BiFunction;

/** Builds /mcp/rw (18 tools) and /mcp/ro (13 read-only tools) Streamable HTTP endpoints. */
final class McpEndpoints implements AutoCloseable {
    private static final String SERVER_NAME = "ghidraMCP";
    private static final String SERVER_VERSION = "0.2.0";

    record ToolDef(
            McpSchema.Tool tool,
            BiFunction<McpSyncServerExchange, McpSchema.CallToolRequest, McpSchema.CallToolResult> handler) {}

    private final HttpServletStreamableServerTransportProvider rwTransport;
    private final HttpServletStreamableServerTransportProvider roTransport;
    private final McpSyncServer rwServer;
    private final McpSyncServer roServer;

    McpEndpoints(InspectService inspect, EditService edit) {
        var mapper = McpJsonDefaults.getMapper();

        rwTransport = HttpServletStreamableServerTransportProvider.builder()
                .jsonMapper(mapper)
                .mcpEndpoint("/mcp/rw")
                .keepAliveInterval(Duration.ofSeconds(30))
                .build();

        roTransport = HttpServletStreamableServerTransportProvider.builder()
                .jsonMapper(mapper)
                .mcpEndpoint("/mcp/ro")
                .keepAliveInterval(Duration.ofSeconds(30))
                .build();

        rwServer = buildServer(rwTransport, ApiError.AccessMode.READ_WRITE, inspect, edit);
        roServer = buildServer(roTransport, ApiError.AccessMode.READ_ONLY, inspect, edit);
    }

    HttpServletStreamableServerTransportProvider rwTransport() {
        return rwTransport;
    }

    HttpServletStreamableServerTransportProvider roTransport() {
        return roTransport;
    }

    private static McpSyncServer buildServer(
            HttpServletStreamableServerTransportProvider transport,
            ApiError.AccessMode mode,
            InspectService inspect,
            EditService edit) {
        String instructions = mode == ApiError.AccessMode.READ_WRITE
                ? "Read-write Ghidra session for a single binary. Read current version with program_info or decompile; pass expected_version to apply_edits, define_type, auto_create_struct, or revert. Semantic mutations trigger automatic per-commit re-analysis and save full revertible project snapshots."
                : "Read-only Ghidra session for a single binary. Write operations are disabled on this endpoint.";
        List<SyncToolSpecification> specs = buildToolDefs(mode, inspect, edit).stream()
                .map(d -> SyncToolSpecification.builder().tool(d.tool()).callHandler(d.handler()).build())
                .toList();
        return McpServer.sync(transport)
                .serverInfo(SERVER_NAME, SERVER_VERSION)
                .instructions(instructions)
                .capabilities(McpSchema.ServerCapabilities.builder().tools(false).build())
                .tools(specs)
                .build();
    }

    static List<ToolDef> buildToolDefs(ApiError.AccessMode mode) {
        return buildToolDefs(mode, null, null);
    }

    static List<ToolDef> buildToolDefs(ApiError.AccessMode mode, InspectService inspect, EditService edit) {
        // HTML escaping would show agents \u003e for > and \u0027 for quotes, in errors and in pseudocode.
        Gson gson = new GsonBuilder().disableHtmlEscaping().create();
        McpSchema.ToolAnnotations readAnn = McpSchema.ToolAnnotations.builder()
                .readOnlyHint(true)
                .destructiveHint(false)
                .idempotentHint(true)
                .openWorldHint(false)
                .build();
        McpSchema.ToolAnnotations writeAnn = McpSchema.ToolAnnotations.builder()
                .readOnlyHint(false)
                .destructiveHint(false)
                .idempotentHint(false)
                .openWorldHint(false)
                .build();
        McpSchema.ToolAnnotations saveAnn = McpSchema.ToolAnnotations.builder()
                .readOnlyHint(false)
                .destructiveHint(false)
                .idempotentHint(true)
                .openWorldHint(false)
                .build();

        List<ToolDef> defs = new ArrayList<>();

        defs.add(def("program_info",
                "Return loaded binary metadata (SHA-256, arch, compiler, memory segments, function/type counts, current_version).",
                schema(List.of(), Map.of()), readAnn, gson,
                (ex, args) -> inspect.programInfo()));

        defs.add(def("list_functions",
                "List analyzed functions with addresses, sizes, and signatures without decompiling.",
                schema(List.of(), Map.of(
                        "filter", strProp("Optional case-insensitive substring matching function name or address."),
                        "sort", enumProp("Sort order: address (default), name, or size.", "address", "name", "size"),
                        "cursor", strProp("Pagination cursor from a previous list_functions call."),
                        "limit", intProp("Page size (1..200, default 50)."))),
                readAnn, gson, (ex, args) -> inspect.listFunctions(args)));

        defs.add(def("list_symbols",
                "List imports, exports, globals, defined strings, classes, or namespaces in paginated form.",
                schema(List.of("kind"), Map.of(
                        "kind", enumProp("Symbol category to list.", "imports", "exports", "globals", "strings", "classes", "namespaces"),
                        "filter", strProp("Optional case-insensitive substring matching symbol name, string text, or address."),
                        "cursor", strProp("Pagination cursor from a previous list_symbols call."),
                        "limit", intProp("Page size (1..200, default 50)."))),
                readAnn, gson, (ex, args) -> inspect.listSymbols(args)));

        defs.add(def("decompile",
                "Decompile one function to C pseudocode plus local/parameter variables (including decompiler HighSymbols), referenced globals, optional warnings, line-to-address map, P-code IR, or alternate simplification style.",
                schema(List.of("target"), decompileProps()),
                readAnn, gson, (ex, args) -> inspect.decompile(args)));

        defs.add(def("disassemble",
                "Read bounded disassembly instructions for a function or starting at an address.",
                schema(List.of("target"), Map.of(
                        "target", strProp("Function name/address or instruction address."),
                        "max_instructions", intProp("Maximum instructions per page (1..400, default 100)."),
                        "cursor", strProp("Pagination cursor from a previous disassemble call."))),
                readAnn, gson, (ex, args) -> inspect.disassemble(args)));

        defs.add(def("get_xrefs",
                "List callers, callees, or cross-references to/from a function or address without decompiling.",
                schema(List.of("target"), Map.of(
                        "target", strProp("Function name/address or target address."),
                        "kind", enumProp("Reference filter: callers, callees, to, from, or all (default all).",
                                "callers", "callees", "to", "from", "all"),
                        "cursor", strProp("Pagination cursor from a previous get_xrefs call."),
                        "limit", intProp("Page size (1..200, default 50)."))),
                readAnn, gson, (ex, args) -> inspect.getXrefs(args)));

        defs.add(def("read_memory",
                "Read raw bytes from program memory (up to 4096 bytes) as hex, UTF-8, u32, or u64 values.",
                schema(List.of("address"), Map.of(
                        "address", strProp("Start address to read (e.g. '0x404020')."),
                        "size", intProp("Number of bytes to read (1..4096, default 64)."),
                        "format", enumProp("Output interpretation: hex (default), utf8, u32, or u64.", "hex", "utf8", "u32", "u64"))),
                readAnn, gson, (ex, args) -> inspect.readMemory(args)));

        defs.add(def("search_code",
                "Search across decompiled pseudocode, disassembly instructions, or raw byte patterns (with optional ?? wildcards).",
                schema(List.of("query", "scope"), Map.of(
                        "query", strProp("Search text for pseudocode/disassembly, or hex bytes like '55 48 ?? e5' for bytes."),
                        "scope", enumProp("Search target: pseudocode, disassembly, or bytes.", "pseudocode", "disassembly", "bytes"),
                        "cursor", strProp("Pagination cursor from a previous search_code call."),
                        "limit", intProp("Max matches per page (1..50, default 20)."))),
                readAnn, gson, (ex, args) -> inspect.searchCode(args)));

        defs.add(def("get_type",
                "Inspect data types (structs, unions, enums, typedefs, pointers) including field offsets and sizes.",
                schema(List.of("query"), Map.of(
                        "query", strProp("Type name or category path substring (or exact name when exact=true)."),
                        "exact", boolProp("Require exact name or path match (default false)."),
                        "cursor", strProp("Pagination cursor from a previous get_type call."),
                        "limit", intProp("Page size (1..50, default 20)."))),
                readAnn, gson, (ex, args) -> inspect.getType(args)));

        defs.add(def("get_cfg",
                "Return the basic-block control-flow graph (blocks, edges, flow types), function flags, and stack frame layout.",
                schema(List.of("target"), Map.of(
                        "target", strProp("Function name or entry/interior address."),
                        "include_instructions", boolProp("Include disassembled instructions inside each block (default false)."))),
                readAnn, gson, (ex, args) -> inspect.getCfg(args)));

        defs.add(def("list_issues",
                "List Ghidra analysis bookmarks and decompile warnings/failures (unresolved stack vars, jumptables, empty bodies) in paginated form.",
                schema(List.of(), Map.of(
                        "kind", enumProp("Issue source filter: bookmarks, decompile, or all (default all).",
                                "bookmarks", "decompile", "all"),
                        "category", strProp("Optional case-insensitive category or warning substring filter."),
                        "cursor", strProp("Pagination cursor from a previous list_issues call."),
                        "limit", intProp("Page size (1..200, default 50)."))),
                readAnn, gson, (ex, args) -> inspect.listIssues(args)));

        defs.add(def("slice_dataflow",
                "Compute a backward or forward High P-code dataflow slice within one function from a variable name and/or instruction address.",
                schema(List.of("target", "direction"), Map.of(
                        "target", strProp("Function name or entry/interior address."),
                        "direction", enumProp("Slice direction along SSA dataflow: backward or forward.", "backward", "forward"),
                        "var_name", strProp("Optional HighSymbol / variable name in target function."),
                        "address", strProp("Optional instruction address inside target function."),
                        "max_ops", intProp("Maximum P-code ops to return (1..500, default 100)."))),
                readAnn, gson, (ex, args) -> inspect.sliceDataflow(args)));

        defs.add(def("emulate_snippet",
                "Execute bounded read-only P-code emulation over a function or code snippet via Ghidra EmulatorHelper without mutating the program.",
                schema(List.of("start_address"), emulateProps()),
                readAnn, gson, (ex, args) -> inspect.emulateSnippet(args)));

        if (mode == ApiError.AccessMode.READ_WRITE) {
            defs.add(def("apply_edits",
                    "Apply 1..50 atomic edits in one transaction, automatically run scoped per-commit Ghidra re-analysis, save a revertible snapshot and new version, and return unified diffs (including propagated callers). "
                            + "var_name is the name decompile showed before this batch, or a name this batch assigned. "
                            + "One failed edit rolls back all of them; the error gives its 0-based edit_index. "
                            + "Function-pointer types need a typedef from define_type first.",
                    schema(List.of("expected_version", "edits"), Map.of(
                            "expected_version", intProp("Optimistic lock version expected before these edits (from program_info or prior edit)."),
                            "reason", strProp("Short human-readable explanation recorded in version history."),
                            "edits", Map.of(
                                    "type", "array",
                                    "minItems", 1,
                                    "maxItems", 50,
                                    "description", "Ordered list of edits. Ops: "
                                            + "create_function{op,target,name?}, "
                                            + "rename_function{op,target,new_name}, "
                                            + "rename_var{op,function,var_name,new_name}, "
                                            + "set_var_type{op,function,var_name,type,allow_resize?} "
                                            + "(allow_resize=true replaces the stack locals a longer type covers), "
                                            + "rename_global{op,target,new_name,function?}, "
                                            + "set_global_type{op,target,type?,volatile?,allow_resize?,function?} "
                                            + "(volatile=true keeps the decompiler from dropping or reordering accesses, e.g. to a flag another "
                                            + "thread writes; without type only the mark changes), "
                                            + "set_signature{op,target,signature,calling_convention?}, "
                                            + "set_custom_signature{op,target,return_type,return_storage,params?,calling_convention?,varargs?,name?}, "
                                            + "override_callsite{op,callsite,signature,function?}, "
                                            + "set_function_flags{op,target,no_return?,inline?,call_fixup?,thunk_target?}, "
                                            + "manage_xref{op,action(add|remove),from,to,ref_type?,operand_index?}, "
                                            + "set_equate{op,address,operand_index,name,value?}, "
                                            + "set_flow_override{op,address,flow(none|branch|call|call_return|return)} "
                                            + "(call_return turns a tail jump through a pointer into a call and clears its jumptable warning), "
                                            + "set_union_field{op,function,address,union_type,field,slot?}, "
                                            + "fix_code_unit{op,action(disassemble|clear|create_array|set_function_body),target,...}, "
                                            + "set_comment{op,target,comment_type?(function|plate|pre|eol|var),var_name?,text}.",
                                    "items", Map.of("type", "object")))),
                    writeAnn, gson, (ex, args) -> edit.applyEdits(mode, actorName(ex), args)));

            defs.add(def("define_type",
                    "Parse a C struct/union/enum/typedef declaration into the program data type manager (optionally replacing existing types and re-analyzing users) and record a new version.",
                    schema(List.of("c_declaration", "expected_version"), Map.of(
                            "c_declaration", strProp("Valid C type declaration(s), e.g. 'typedef struct { uint32_t a; uint32_t b; } State;'."),
                            "category", strProp("Target Ghidra DataType category path (default '/mcp')."),
                            "replace", boolProp("Overwrite existing types with matching paths using REPLACE_HANDLER and re-analyze referencing functions (default false)."),
                            "expected_version", intProp("Optimistic lock version expected before defining this type."),
                            "reason", strProp("Short explanation recorded in version history."))),
                    writeAnn, gson, (ex, args) -> edit.defineType(mode, actorName(ex), args)));

            defs.add(def("auto_create_struct",
                    "Recover a struct layout from pointer dereferences of a function variable/parameter via Ghidra FillOutStructureHelper, apply struct*, re-analyze, and record a new version.",
                    schema(List.of("expected_version", "function", "var_name"), Map.of(
                            "expected_version", intProp("Optimistic lock version expected before recovering this struct."),
                            "function", strProp("Function name or entry/interior address containing the variable."),
                            "var_name", strProp("Pointer variable or parameter name whose dereferences define struct fields."),
                            "struct_name", strProp("Optional explicit struct name (otherwise Ghidra auto-generates a unique name)."),
                            "category", strProp("Target Ghidra DataType category path (default '/mcp')."),
                            "reason", strProp("Short explanation recorded in version history."))),
                    writeAnn, gson, (ex, args) -> edit.autoCreateStruct(mode, actorName(ex), args)));

            defs.add(def("revert",
                    "Revert committed changes cleanly to an earlier version using saved commit project snapshots (or stored inverse operations for legacy workspaces), creating a new linear revert version.",
                    schema(List.of("to_version", "expected_version"), Map.of(
                            "to_version", intProp("Target version >= 0 and < current version to revert back to."),
                            "expected_version", intProp("Current version expected before applying this revert."),
                            "reason", strProp("Optional explanation recorded in version history."))),
                    writeAnn, gson, (ex, args) -> edit.revert(mode, actorName(ex), args)));

            defs.add(def("save_checkpoint",
                    "Label the current saved version with an optional checkpoint name.",
                    schema(List.of(), Map.of(
                            "label", strProp("Optional checkpoint label shown in version history and WebUI."))),
                    saveAnn, gson, (ex, args) -> edit.saveCheckpoint(mode, actorName(ex), args)));
        }

        return defs;
    }

    @FunctionalInterface
    private interface HandlerWork {
        Map<String, Object> call(McpSyncServerExchange exchange, Map<String, Object> args) throws Exception;
    }

    private static ToolDef def(
            String name,
            String description,
            Map<String, Object> schema,
            McpSchema.ToolAnnotations annotations,
            Gson gson,
            HandlerWork work) {
        McpSchema.Tool tool = McpSchema.Tool.builder()
                .name(name)
                .description(description)
                .inputSchema(schema)
                .annotations(annotations)
                .build();
        BiFunction<McpSyncServerExchange, McpSchema.CallToolRequest, McpSchema.CallToolResult> handler =
                (exchange, request) -> {
                    try {
                        Map<String, Object> args = request.arguments() == null ? Map.of() : request.arguments();
                        Map<String, Object> res = work.call(exchange, args);
                        return McpSchema.CallToolResult.builder()
                                .addTextContent(gson.toJson(res))
                                .build();
                    } catch (ApiError err) {
                        Map<String, Object> detail = new LinkedHashMap<>();
                        detail.put("code", err.code);
                        detail.put("message", err.agentMessage());
                        if (err.currentVersion != null) detail.put("current_version", err.currentVersion);
                        detail.putAll(err.details);
                        return McpSchema.CallToolResult.builder()
                                .addTextContent(gson.toJson(Map.of("ok", false, "error", detail)))
                                .isError(true)
                                .build();
                    } catch (Exception ex) {
                        String msg = "Unexpected server error in " + name + ": " + ex.getClass().getSimpleName()
                                + (ex.getMessage() == null ? "" : ": " + ex.getMessage());
                        return McpSchema.CallToolResult.builder()
                                .addTextContent(gson.toJson(Map.of("ok", false, "error",
                                        Map.of("code", "OPERATION_FAILED", "message", msg))))
                                .isError(true)
                                .build();
                    }
                };
        return new ToolDef(tool, handler);
    }

    private static String actorName(McpSyncServerExchange exchange) {
        if (exchange != null && exchange.getClientInfo() != null && exchange.getClientInfo().name() != null) {
            return exchange.getClientInfo().name();
        }
        return "mcp-rw";
    }

    private static Map<String, Object> schema(List<String> required, Map<String, Object> properties) {
        Map<String, Object> m = new LinkedHashMap<>();
        m.put("type", "object");
        m.put("properties", properties);
        m.put("required", required);
        m.put("additionalProperties", false);
        return m;
    }

    private static Map<String, Object> strProp(String description) {
        return Map.of("type", "string", "description", description);
    }

    private static Map<String, Object> intProp(String description) {
        return Map.of("type", "integer", "description", description);
    }

    private static Map<String, Object> boolProp(String description) {
        return Map.of("type", "boolean", "description", description);
    }

    private static Map<String, Object> decompileProps() {
        Map<String, Object> props = new LinkedHashMap<>();
        props.put("target", strProp("Function entry address (e.g. '0x40116d' or '0040116d') or exact function name."));
        props.put("include_vars", boolProp("Include local variables, parameters, and referenced globals (default true)."));
        props.put("offset", intProp("Character offset into pseudocode for large functions (default 0)."));
        props.put("include_warnings", boolProp("Include decompiler WARNING comments and empty-body/jumptable triage flags (default false)."));
        props.put("include_line_map", boolProp("Include mapping from C line numbers to machine instruction addresses (default false)."));
        props.put("include_pcode", enumProp("Include P-code ops: none (default), high (HighFunction IR), or raw (instruction P-code).",
                "none", "high", "raw"));
        props.put("simplification_style", enumProp("Decompiler simplification pass style: decompile (default), firstpass, or normalize.",
                "decompile", "firstpass", "normalize"));
        return props;
    }

    private static Map<String, Object> emulateProps() {
        Map<String, Object> props = new LinkedHashMap<>();
        props.put("start_address", strProp("Function name or start address where P-code execution begins."));
        props.put("max_steps", intProp("Maximum instruction steps before halting (1..50000, default 1000)."));
        props.put("stop_addresses", Map.of(
                "type", "array",
                "description", "Optional list of breakpoint addresses that halt emulation before executing the instruction.",
                "items", Map.of("type", "string")));
        props.put("registers", Map.of(
                "type", "object",
                "description", "Optional initial register values keyed by register name (integers or 0x-prefixed hex strings)."));
        props.put("memory_writes", Map.of(
                "type", "array",
                "description", "Optional memory seed writes before execution: objects with {address, hex}.",
                "items", Map.of("type", "object")));
        props.put("memory_reads", Map.of(
                "type", "array",
                "description", "Optional post-execution memory reads: objects with {address, size}.",
                "items", Map.of("type", "object")));
        props.put("read_registers", Map.of(
                "type", "array",
                "description", "Optional subset of register names to read after emulation completes.",
                "items", Map.of("type", "string")));
        return props;
    }

    private static Map<String, Object> enumProp(String description, String... values) {
        return Map.of("type", "string", "description", description, "enum", List.of(values));
    }

    @Override
    public void close() {
        try { rwServer.closeGracefully(); } catch (Exception ignored) {}
        try { roServer.closeGracefully(); } catch (Exception ignored) {}
        try { rwTransport.closeGracefully().block(Duration.ofSeconds(2)); } catch (Exception ignored) {}
        try { roTransport.closeGracefully().block(Duration.ofSeconds(2)); } catch (Exception ignored) {}
    }
}

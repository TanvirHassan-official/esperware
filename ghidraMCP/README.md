# ghidraMCP internals and architecture

`ghidraMCP` is a standalone headless Java application that embeds Ghidra 12.1.4, Jetty 12, SQLite, and the MCP Java SDK 2.1.0 inside one JVM. It runs without Swing, AWT windows, or `Xvfb`.

## Component architecture

```mermaid
flowchart LR
	Boot["Bootstrap (AppClassLoader)"] --> Launch["GhidraMcpLauncher (GhidraClassLoader)"]
	Launch --> Jetty["Embedded Jetty 12 (Virtual / Servlet Threads)"]
	Launch --> WS["ProgramWorkspace (GhidraProject + DecompInterface Pool)"]
	Launch --> VS["VersionStore (SQLite WAL + SSE Subscribers)"]

	Jetty --> RW["/mcp/rw (18 tools, READ_WRITE)"]
	Jetty --> RO["/mcp/ro (13 tools, READ_ONLY)"]
	Jetty --> API["WebApiServlet (/api/v1/* + SSE)"]

	RW --> IS["InspectService"]
	RW --> ES["EditService"]
	RO --> IS
	IS --> EM["EmulationService"]
	API --> IS
	API --> VS

	IS --> WS
	EM --> WS
	ES --> WS
	ES --> VS
```

| Class | Role |
|---|---|
| `Bootstrap` | Minimal entry point loaded on `AppClassLoader` alongside Ghidra `Utility.jar`. |
| `GhidraMcpLauncher` | Implements `GhidraLaunchable`; parses flags, boots Jetty and Ghidra, writes `ready.json`, and coordinates shutdown. |
| `ProgramAnalyzer` | Configures ELF import (`ProgramLoader`), multi-pass analyzers (Parameter ID, Variadic override, RTTI, Linux syscalls), scoped per-commit re-analysis, and `DecompileOptions`. |
| `ProgramWorkspace` | Owns the `GhidraProject` and `Program`, SHA-256 project cache, immutable commit snapshots (`snapshots/v<N>/`), `ReentrantReadWriteLock`, `DecompInterface` pool, and decompile cache. |
| `InspectService` | Implements the 13 read-only MCP queries (including CFG/stack frame, bookmark/decompile issue triage, High P-code dataflow slicing, and P-code/line-map/style decompile options) and live inspection REST handlers under read lock. |
| `EmulationService` | Executes bounded read-only P-code emulation (`emulate_snippet`) via Ghidra `EmulatorHelper` with memory write tracking and synthetic return traps. |
| `ProgramExporter` | Exports zero-duplication pseudocode (`src/`), `types.h`, `symbols.json`, `functions.jsonl`, `callgraph.jsonl`, and `manifest.json` to `<work-dir>/code/v<N>/` via `--dump` or `POST /api/v1/export`. |
| `EditService` | Enforces `AccessMode.READ_WRITE`, checks `expected_version`, applies 15 atomic `apply_edits` ops, `define_type` (with optional `replace`), and `auto_create_struct` (`FillOutStructureHelper`), runs scoped per-commit re-analysis, computes diffs, and executes lossless snapshot reverts under write lock. |
| `VersionStore` | SQLite WAL ledger storing `v0` metadata, ordered mutation versions, inverse operations, function diffs, checkpoints, and SSE event listeners. |
| `McpEndpoints` | Registers the read-only and read-write MCP transports with tool annotations. |
| `WebApiServlet` | Serves the `/api/v1/*` JSON inspection and history routes, the SSE event stream, export, and shutdown. |
| `ApiError` | Typed fault (`code`, `currentVersion`), `AccessMode` enum, request argument validation, cursor codec, and LCS unified diff generator. |

Each version's export is published in one atomic directory move. Repeat exports reuse the snapshot after checking the manifest and listed files. An incomplete snapshot produces a CLI error or HTTP `409` with code `INCOMPLETE_EXPORT`.

## REST and SSE API

`WebApiServlet` exposes read parity with the MCP inspection tools plus history, export, and lifecycle routes:

- `GET /api/v1/health`: liveness and phase (`analyzing`, `ready`, `error`, or `recovery_required`). Requires no bearer token.
- `GET /api/v1/status`: program metadata, MCP URLs, and uptime.
- `GET /api/v1/versions` and `GET /api/v1/versions/<v>`: version summaries and single-version details with operations and diffs.
- `GET /api/v1/diff`: cumulative range diff across `from`, `to`, and an optional `function` filter.
- `GET /api/v1/functions` and `GET /api/v1/functions/<target>`: paginated function list and single-function decompilation with `offset`, optional `include_warnings`, `include_line_map`, `include_pcode` (`none|high|raw`), `simplification_style` (`decompile|firstpass|normalize`), `disasm=true`, `disasm_cursor`, and `max_instructions`. Path decoding preserves literal `+` characters in function names.
- `GET /api/v1/symbols`, `GET /api/v1/xrefs`, `GET /api/v1/memory`, `GET /api/v1/search`, `GET /api/v1/types`, `GET /api/v1/cfg`, `GET /api/v1/issues`, and `GET /api/v1/slice`: read-only inspection routes matching the corresponding MCP tools (`emulate_snippet` is exposed over MCP).
- `GET /api/v1/events`: Server-Sent Events stream capped at 16 concurrent subscribers. Returns HTTP `503` with code `TOO_MANY_STREAMS` when full.
- `POST /api/v1/export` and `POST /api/v1/shutdown`: write-authenticated export and graceful shutdown.

Typed `ApiError` responses map `RECOVERY_REQUIRED` and `DECOMPILER_BUSY` to HTTP `503`, `INCOMPLETE_EXPORT` and `STALE_VERSION` to HTTP `409`, codes containing `NOT_FOUND` to HTTP `404`, and other errors to HTTP `400`.

## Classloader and headless boot

Ghidra requires `-Djava.system.class.loader=ghidra.GhidraClassLoader`. Because `GhidraClassLoader` delegates parent-first to `AppClassLoader`, placing server classes on the JVM `-cp` makes them unable to resolve Ghidra module classes loaded later into `GhidraClassLoader`.

`build.gradle` splits the build into two artifacts:

1. `bootstrap.jar` contains only `Bootstrap`, which depends solely on JDK classes and `Utility.jar`.
2. `build/server/lib/*.jar` contains `ghidraMCP-0.2.0.jar`, Jetty, MCP SDK, Jackson, Gson, SLF4J 2, and `sqlite-jdbc`.

`Bootstrap.main` adds `lib/*.jar` to `GhidraClassLoader` first (so SLF4J 2.0.17 wins over Ghidra's bundled SLF4J 1.7.25), calls `GhidraLauncher.initializeGhidraEnvironment()` to append Ghidra's modules, and reflectively invokes `GhidraMcpLauncher.launch`.

`GhidraMcpLauncher` initializes Ghidra via `Application.initializeApplication(layout, new HeadlessGhidraApplicationConfiguration())`. `bin/log4j-headless.xml` routes `console`, `detail`, and `script` appenders to `SYSTEM_ERR` at level `WARN`, keeping `stdout` clean for the single ready JSON line.

## Startup, Jetty proxying, and shutdown

Jetty starts before Ghidra opens the binary. Two `ProxyServlet` placeholders on `/mcp/rw` and `/mcp/ro` return HTTP `503` while `WebApiServlet` serves `/api/v1/health` with `status: "analyzing"`. Once `ProgramWorkspace` and `VersionStore` finish initialization, `GhidraMcpLauncher` attaches the real MCP transports, marks the servlet `ready`, writes `ready.json` atomically via `.tmp` rename, and prints the ready JSON line to `stdout`.

On shutdown, `GhidraMcpLauncher` removes `ready.json`, interrupts the event workers, and closes Jetty, the MCP transports, SQLite, and the Ghidra project. Each successful edit is already saved. `POST /api/v1/shutdown` registers before Ghidra analysis starts, so it can stop the server while `/api/v1/health` still reports `analyzing`.

## Workspace concurrency, caching, and Ghidra internals

- **Project lifecycle and SHA-256 cache**: `ProgramWorkspace.open` checks `--work-dir/ghidra-project/workspace.gpr` first to resume an existing session. On a cold run, it hashes the input binary; if `<cache-dir>/<sha256>/workspace.gpr` exists and matches the current `ProgramAnalyzer` fingerprint, it copies that project (skipping `*.lock*` files) into `--work-dir`. Otherwise (or when a stale cache entry has a mismatched analysis fingerprint) it imports the binary via `ProgramLoader`, runs `ProgramAnalyzer.analyze(...)`, records the analysis version and fingerprint, persists via `project.save(program)`, and populates/replaces the cache atomically via a temporary sibling directory.
- **Canonical Linux x86 ELF analysis & decompiler pipeline**: `ProgramAnalyzer` runs Ghidra 12.1.4 with `Decompiler Parameter ID` (180s timeout, committing data types without locking premature `void` returns), `Variadic Function Signature Override`, `Condense Filler Bytes`, `x86 Constant Reference Analyzer.Create Data from pointer`, `Shared Return Calls.Allow Conditional Jumps`, shorter string length thresholds, `RecoverClassesFromRTTIScript.java`, `ResolveX86orX64LinuxSyscallsScript.java`, and a second `Decompiler Parameter ID` pass. Optional `--gdt` (`GHIDRA_MCP_GDT`), `--fidb` (`GHIDRA_MCP_FIDB`), and `--library-path` (`GHIDRA_MCP_LIBRARY_PATH`) assets are attached at import/analysis time and hashed into the cache fingerprint. Pooled `DecompInterface` instances apply `DecompileOptions` with `nullToken=true`, `inplaceTokens=true`, `noCastPrint=false`, 120s timeout, 500k max instructions, 4096 max jump-table entries, and 200 MB payload limit. `decompileDetailed` resets non-default simplification styles back to `decompile` and flushes before returning pooled instances.
- **Volatile globals**: `set_global_type` accepts `volatile: true|false`. Without `type` it marks or unmarks the existing data unit; a later retype keeps the mark unless the edit says otherwise. `revert` restores the earlier state.
- **Tail jumps through a pointer**: `set_flow_override` with `call_return` on the `JMP` shows it as a call and removes the jumptable warning.
- **Retyping over split locals**: `set_var_type` with `allow_resize: true` removes the stack locals the longer type covers.
- **Tail calls**: `get_xrefs` callers/callees and `callgraph.jsonl` count a jump to another function's entry as a call.
- **Automatic scoped per-commit re-analysis**: Every mutating commit tracks impacted addresses and functions via `ProgramAnalyzer.CommitImpact`. Inside the commit transaction, `ProgramAnalyzer.reanalyzeAfterCommit` runs scoped `X86Analyzer` / `ConstantPropagationAnalyzer`, `DecompilerSwitchAnalyzer`, `FindNoReturnFunctionsAnalyzer`, and `DecompilerFunctionAnalyzer` passes on the affected slice (and up to 16 callers or referencing functions), appends propagated caller diffs, and skips re-analysis completely for pure cosmetic edits (`rename_*`, `set_comment`, `set_equate`).
- **Locking and decompiler pooling**: Read queries acquire `rwLock.readLock()` and borrow one `DecompInterface` from a bounded `ArrayBlockingQueue` (default size `2`), allowing concurrent read-only subagent calls. Mutations acquire `rwLock.writeLock()`, invalidate `decompileCache` (up to `512` immutable entries), and flush every `DecompInterface` cache.
- **Decompiler vs database variables**: `Function.getAllVariables()` omits variables synthesized only in decompiler output (`local_*`, `uVar*`, `param_*`). `ProgramWorkspace.extractVariables` merges `HighFunction.getLocalSymbolMap().getSymbols()` with DB variables. `EditService` resolves `HighSymbol` targets and commits renames, types, and variable comments back to the Ghidra database via `HighFunctionDBUtil.updateDBVariable(...)`, tracking intra-batch aliases so a later op in the same `apply_edits` array sees an earlier rename.
- **Data types and global safety**: `InspectService.getType` searches both `program.getDataTypeManager()` and `BuiltInDataTypeManager.getDataTypeManager()`. `EditService.defineType` parses C declarations inside an isolated `StandAloneDataTypeManager` first so invalid C cannot mutate the program. `parseType` accepts full category paths, unique short names (including pointers/arrays), and C primitives. Global type updates enforce non-executable memory with no instructions; larger replacements or overlays across adjacent globals require `allow_resize=true`, which captures every overwritten data unit (and its comments) for lossless multi-op `revert`. Dynamic data types such as `/string` also record their byte length so `revert` restores them cleanly. `set_signature` preserves variadic flags.
- `create_function` disassembles code when needed and creates a function. `EditService` uses Ghidra's managed transaction to roll back an edit if the error occurs before the project save begins.
- **Program metadata and memory reads**: `InspectService` filters `entry_points` to executable non-external functions, marks external-block thunks with `external: true` in function lists, and excludes them from pseudocode search and exports. Segment metadata includes `initialized`, `overlay`, and `external` flags. `read_memory` rejects uninitialized memory blocks and clamps reads to block bounds up to 4096 bytes.
- Pseudocode search uses a three-second decompiler budget per page. If the budget runs out, its cursor resumes at the next unprocessed function. If the budget expires before any function finishes, the server returns `DECOMPILER_BUSY`, which maps to HTTP `503` on `/api/v1/search`.
- Each event stream uses a worker and a bounded queue. A shutdown, disconnect, or full queue stops the worker. Idle connections send a heartbeat every five seconds. Edit requests only enqueue events.

## Version store and rollback

`VersionStore` persists a linear ledger in `--work-dir/history.sqlite` with WAL mode and `synchronous=FULL`.

- `meta` stores binary metadata and tracks the pending version and the first version recorded with the current type rules.
- `versions`: stores sequential `version` (`0` for `initial`), `parent_version`, `created_at`, `actor`, `operation`, `reason`, `checkpoint_label`, `ops_json`, `inverse_ops_json`, and `functions_json`.
- `function_diffs`: stores per-touched-function `before_c`, `after_c`, `diff_text`, and `decompile_status`.

Every edit checks `expected_version` before making changes. The server writes the candidate version and diffs to SQLite as pending. It saves the project with the same version number, then publishes the version in the ledger. Startup compares the pending version with the saved project and either publishes or discards the pending row. If the saved and recorded versions cannot be reconciled, startup fails. If a save or publication fails during an edit, inspection returns HTTP 503 and health reports `recovery_required` until restart.

Older projects have no saved version number. On first open, the server pairs the saved project with the current ledger version and starts tracking that pair. An inconsistency from a crash before the upgrade cannot be detected by the new marker.

In `apply_edits`, `var_name` means the name `decompile` showed before the batch, or a name the batch assigned; the server follows the variable when earlier edits renumber `uVar*` names. If it was split, merged or removed, the batch fails with `VARIABLE_CHANGED`. A failed batch changes nothing and reports `edit_index` and `op`; `VARIABLE_NOT_FOUND` also lists `available_variables`. Signatures and types do not accept inline function pointers: declare a typedef with `define_type` first. Tool errors are JSON text, `{"ok":false,"error":{"code","message"}}`, where `message` says what failed and what to do next; argument schema errors come from the MCP library as plain text.

`revert` restores `--work-dir/snapshots/v<N>/` atomically when present (`revert_mode: "snapshot"`), making every mutation and per-commit re-analysis (including `define_type` with `replace=true`, `auto_create_struct`, custom storage signatures, `override_callsite`, `fix_code_unit`, and reverting a revert) losslessly reversible while recording a new linear version and snapshot. Legacy workspaces without snapshots fall back to stored `inverse_ops_json` and return `REVERT_UNAVAILABLE` across non-reversible entries. `save_checkpoint` labels the current saved version.

Range diffs compare pseudocode by function address. When a name filter matches a function, the diff includes its earlier edits in the range under other names. Address filters accept both zero-padded hex addresses and short `0x`-prefixed hex addresses.

## Transport and access control

- **Role isolation**: `McpEndpoints` mounts `/mcp/ro` with only the 13 read tool specifications (`readOnlyHint = true`) and `/mcp/rw` with all 18 tools (`apply_edits`, `define_type`, `auto_create_struct`, `revert`, `save_checkpoint` marked `readOnlyHint = false`). `EditService` also checks `AccessMode.READ_WRITE` at entry as defense in depth.
- A single HTTP filter checks the host, origin, and bearer token for both transports. It accepts loopback hosts, the configured bind host, and the host from `--public-url`. Browser requests may use the server's own origin, the `--public-url` origin, or the value of `--cors-origin`. `--cors-origin` accepts one explicit origin, `null`, or `loopback` for any HTTP or HTTPS origin on `127.0.0.1`, `localhost`, or `[::1]` with a valid port and no path, query, fragment, or userinfo. The server rejects `*`.
- When tokens are configured, either token authorizes inspection, including the REST and event routes. The write token authorizes mutations, `POST /api/v1/export`, and shutdown. The health endpoint can load without a token. The WebUI calls the REST and SSE endpoints over HTTP.

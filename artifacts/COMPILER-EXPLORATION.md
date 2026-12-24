# Compiler and Ghidra examples

These programs use C11 and isolate constructs that GCC and Clang lower in
different ways. The profiles keep the target at generic x86-64 unless a profile
adds an explicit ISA extension. Each program gets only the profiles that
exercise its source.

## Build and dump an example

```sh
just artifacts
just dump test-loop-nesting
```

`just artifacts` compiles each source directory into binaries. `just dump`
imports both the DWARF-bearing and stripped binaries into Ghidra. Compare them
under `.tmp/<program>/<profile>/<unstripped|stripped>/`. To inspect a different
program, replace `test-loop-nesting` with its directory name from the table below.

## Examples

| Program               | What the source demonstrates                                                                                                                                                                                                                                  | Profile comparisons                                                                                                                                                                                                                                                                                                                                                                                                                    |
| --------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `test-switch-lowering`     | Dense switch, sparse switch, and a switch that returns constants.                                                                                                                                                                                             | `-O0`, `-O1`, `-O2`, `-Os`, and `-Oz`; default lowering versus `-fno-jump-tables`. A constant-return switch can become a data lookup instead of a table of code addresses.                                                                                                                                                                                                                                                             |
| `test-loop-forms`          | Equivalent `for`, `while`, and `do-while` sums; a `for` with two initializers and two updates; two counters advancing at different rates; a fixed-trip recurrence.                                                                                            | Compare optimization levels, explicit loop unrolling, and scalar-only output (`-fno-tree-vectorize` for GCC; `-fno-vectorize -fno-slp-vectorize` for Clang). Check whether different syntax becomes the same loop.                                                                                                                                                                                                                     |
| `test-loop-nesting`        | Two-dimensional and three-dimensional row-major traversal with three nested loops.                                                                                                                                                                            | Compare `-O0`, `-O2`, `-O3`, unrolling, and scalar-only profiles. Follow induction variables, multiply/add index calculations, and loop exits at each nesting level.                                                                                                                                                                                                                                                                   |
| `test-loop-control`        | `break`, `continue`, reverse traversal, and pointer induction.                                                                                                                                                                                                | Compare `-O0`, `-O2`, and scalar-only output. Compare branch placement and pointer increments with indexed access.                                                                                                                                                                                                                                                                                                                     |
| `test-loop-vectorization`  | Integer and floating-point loops, reductions, paired `restrict` and non-`restrict` operations, and elementwise multiply-add.                                                                                                                                  | Compare scalar output, `-O2`/`-O3`, SSE2 baseline, `-mavx`, `-mavx2`, AVX-512F with 512-bit vector preference, and `-mavx2 -mfma`. Distinct output arrays keep both aliasing variants observable. `restrict` promises that the output does not overlap accessed input ranges; the read-only inputs may overlap each other. The elementwise multiply-add shows packed FMA; reductions obey separate floating-point reassociation rules. |
| `test-call-abi`            | Direct calls; six and seven integer arguments; mixed integer and floating-point arguments; small and large integer structs plus a small floating-point struct passed and returned by value; an indirect call; a tail call; variadic floating-point arguments. | `-O0`, `-O2`, `-fno-optimize-sibling-calls`, `-Os`, and `-Oz`. Look at register arguments, stack arguments, hidden return pointers, indirect call targets, tail-call jumps, and variadic register-save handling.                                                                                                                                                                                                                       |
| `test-recursion`           | Tail recursion, non-tail recursion, and an iterative equivalent.                                                                                                                                                                                              | Compare `-O0`, `-O2`, sibling-call optimization, and scalar-only output. Check which recursive calls become loops; the non-tail recurrence applies an operation after its recursive call to retain recursive stack use under these compilers.                                                                                                                                                                                          |
| `test-inline-decisions`    | Small private helper functions called from one pipeline.                                                                                                                                                                                                      | Compare `-O0`, `-O2`, `-fno-inline`, `-Os`, and `-Oz`. This isolates inlining heuristics from ABI mechanics.                                                                                                                                                                                                                                                                                                                           |
| `test-lto-cross-file`      | Functions declared in one file and defined in two other files, including a fixed-argument pipeline.                                                                                                                                                           | `-O2` versus `-flto`. Look for calls that disappear and constants propagated across translation units.                                                                                                                                                                                                                                                                                                                                 |
| `test-arithmetic-lowering` | Signed and unsigned division and remainder by constants, minimum selection, and absolute value.                                                                                                                                                               | `-O0` versus `-O2`. Look for multiply-and-shift sequences, sign correction, conditional moves, and branches.                                                                                                                                                                                                                                                                                                                           |
| `test-memory-idioms`       | Non-overlapping byte-copy and byte-clear loops plus a checksum.                                                                                                                                                                                               | GCC: `-fno-tree-loop-distribute-patterns`; Clang: `-fno-builtin`. Compare loops with `memcpy`/`memset` calls or inline memory operations.                                                                                                                                                                                                                                                                                              |
| `test-dynamic-memory`      | `calloc`, `realloc`, allocation-failure cleanup, and `free`.                                                                                                                                                                                                  | `-O0` versus `-O2`. Follow pointer updates, null checks, and cleanup paths.                                                                                                                                                                                                                                                                                                                                                            |
| `test-struct-layout`       | Padded records, bit fields, `typedef`, `enum`, `union`, `sizeof`, and `offsetof`.                                                                                                                                                                             | `-O0`, `-O2`, `-fpack-struct=1`, and `-fshort-enums`. Compare member offsets, load widths, masks, shifts, and the consequences of changing layout.                                                                                                                                                                                                                                                                                     |
| `test-object-storage`      | Automatic and static locals, global and file-static objects, thread-local data, `const`, `volatile`, integer widths, signed extension, unsigned extension, and named constants.                                                                               | `-O0` versus `-O2`. Watch which objects need storage, which constants become immediates, and how TLS and volatile accesses remain visible. The signed narrow value can be negative, so widening preserves its sign.                                                                                                                                                                                                                    |
| `test-stack-layout`        | Fixed and variable-length local byte arrays that remain in memory.                                                                                                                                                                                            | `-O0`, `-O2`, frame-pointer, stack-protector, and CET profiles. Look for frame setup, dynamic stack adjustment, a stack canary and failure path, and `endbr64` entry instructions.                                                                                                                                                                                                                                                     |
| `test-pie-relocations`     | Global data, a lookup table, and a statically initialized function pointer.                                                                                                                                                                                   | Non-PIE versus PIE. Inspect relocations and addressing as well as pseudocode; x86-64 may use RIP-relative addressing in both.                                                                                                                                                                                                                                                                                                          |
| `test-floating-point`      | A weighted sum, `sqrt`, an ordered comparison, and `fmod`.                                                                                                                                                                                                    | Compare strict output with `-ffast-math`. Look for NaN-aware comparison, math-call, and reassociation changes. SIMD width and FMA are isolated in `test-loop-vectorization`.                                                                                                                                                                                                                                                                |
| `test-long-double`         | Cancellation with `double` versus extended `long double` arithmetic.                                                                                                                                                                                          | GCC and Clang at `-O0`/`-O2`; GCC also compares `-mfpmath=387`. Follow SSE2 versus x87 instructions, 80-bit loads/stores, and the different precision.                                                                                                                                                                                                                                                                                 |
| `test-libc-calls`          | String literals, `strlen`, `strcmp`, `printf`, and formatted output.                                                                                                                                                                                          | Compare GCC and Clang at `-O0`/`-O2`, then `-fno-plt`. Follow `.rodata` references, PLT/GOT call sites, and string arguments.                                                                                                                                                                                                                                                                                                          |
| `test-pointer-structures`  | A self-referential linked-list node and an array of records.                                                                                                                                                                                                  | GCC and Clang at `-O0` and `-O2`. Follow pointer chasing, member offsets, and array strides.                                                                                                                                                                                                                                                                                                                                           |
| `test-bit-idioms`          | Rotate, byte swap, population count, and trailing-zero count.                                                                                                                                                                                                 | Compare x86-64 baseline, `-mpopcnt`, and `-mbmi` separately. Check for `rol`, `bswap`, `popcnt`, `tzcnt`, and BMI `andn` or compiler-generated alternatives.                                                                                                                                                                                                                                                                           |
| `test-glib-collections`    | GLib `GArray`, `GHashTable`, iteration, and a sort callback.                                                                                                                                                                                                  | GCC and Clang at `-O0` and `-O2`. GLib calls remain external; follow data and callbacks across the library boundary.                                                                                                                                                                                                                                                                                                                   |
| `test-pthread-sync`        | Two real POSIX threads hand off a non-atomic payload through C11 release/acquire atomics.                                                                                                                                                                     | GCC and Clang at `-O0` and `-O2` with `-pthread`. Follow thread creation, the atomic wait loop, and why the payload read is synchronized.                                                                                                                                                                                                                                                                                              |
| `test-atomic-operations`   | Atomic increments, acquire/release publication, sequentially consistent store, and compare-exchange using C11 `<stdatomic.h>`.                                                                                                                                | `-O0` versus `-O2`. This compares instruction lowering in one thread, not a synchronization protocol. On x86-64, some memory orders share instructions; the sequentially consistent store and compare-exchange show `xchg`/`lock cmpxchg`.                                                                                                                                                                                             |

`test-struct-layout` defines a `typedef`'d `enum`, a `union`, a struct that contains
both, and bit fields. Its `-fshort-enums` profiles show how an enum's storage
width can change the enclosing layout. `-fpack-struct=1` changes padding.
These user-defined types (UDTs) have dedicated source and profile comparisons.

## Why these optimization levels

- `-O0` is the readable reference. It preserves many source-level operations
  and gives you a useful contrast for optimized control flow.
- `-O2` is the main optimized baseline. Current GCC and Clang can vectorize at
  `-O2`, so use the explicit no-vectorization profiles when you need scalar
  code.
- `-O1` is included for loops and switches as a middle point. It is not
  repeated across every example.
- `-O3` and explicit loop-unrolling profiles are limited to loop examples.
  They are most useful where unrolling or more aggressive vectorization has work
  to act on. Clang's explicit `-fno-unroll-loops` profile gives a real contrast
  because `-O2 -funroll-loops` duplicates its default behavior.
- `-Os` and `-Oz` are assigned to switches and helper-heavy inlining, where size
  heuristics can change dispatch tables and whether calls remain. The ABI example
  marks its helpers no-inline, so size profiles are kept out of that comparison.

When you compare GCC with Clang, keep the flags and source the same. When you
compare one compiler option, keep the compiler and optimization level the same.
The compilers can still make different choices because their optimization
passes are different.

## x86-64 and SIMD

Every baseline uses `-march=x86-64 -mtune=generic`. On x86-64, that baseline
includes SSE2. ISA profiles explicitly request x86-64 extensions; AVX2 includes
AVX features, while FMA is a separate extension:

- `-mavx` adds AVX floating-point vectors and VEX instruction encodings. It
  does not add 256-bit integer arithmetic.
- `-mavx2` adds 256-bit integer vector operations as well as the AVX features.
- `-mavx512f` adds 512-bit vector instructions; its profile asks the compiler to
  prefer 512-bit vectors so the loop example can show `zmm` operations.
- `-mfma` is separate. The FMA profile enables it and sets
  `-ffp-contract=fast` explicitly.

These profiles describe x86-64 instruction sets in general. They are not chosen
from the build machine's CPU model. A binary using an extension requires a
processor that supports that extension if you run it.

## Symbols and Ghidra recovery

The builder compiles every variant with `-g`, then writes both an unstripped ELF
and a stripped copy. The source and generated instructions are the same. The
unstripped binary contains DWARF and symbols; the stripped binary asks Ghidra to
recover names, types, and function boundaries from less metadata. Compare the
two outputs for the same profile to see what Ghidra inferred.

`test-libc-calls` adds the everyday string and formatted-output boundary: literals
live in read-only data, while library calls and arguments cross into libc.
`test-pointer-structures` shows a linked record and an array of records; `test-bit-idioms`
shows operations that may become dedicated x86 instructions.

The examples cover ordinary variables and constants directly. A C macro is
expanded before compilation, so it usually has no distinct machine-code form;
the resulting expression is what the compiler sees. `enum` constants are also
compile-time values. The `const` local in `test-object-storage` depends on runtime
input, while the `volatile` global forces observable memory accesses.

On x86-64, `long double` uses the 80-bit extended format and x87 instructions.
GCC's `-mfpmath=387` also selects x87 for ordinary floating-point operations;
Clang does not support that flag, but still uses x87 for `long double`.

The examples do not attempt to teach every part of C syntax. They cover scalar
types, arrays, pointers, dynamic allocation, functions, control flow,
recursion, storage duration, qualifiers, UDTs, variadic calls, and atomics.
They omit `register` because modern register allocation makes that hint
uninformative. They omit `goto` because it lowers to the same branch edges
already shown by loops and `break`/`continue`. They omit warning-only flags,
spelling-only differences, and undefined-behavior tricks. Those either leave
the binary unchanged or make results compiler-dependent. The AVX-512 profile
requires an AVX-512-capable processor if you run its binary. C++-only constructs
such as exceptions and RTTI are outside this C curriculum.

The GLib build profile uses `pkg-config` to find platform-specific headers and
linker flags. The pinned build image installs GLib and `pkgconf`; the host build
needs GLib development files and `pkg-config` too.

## Profile rules

`profiles.toml` defines compiler, flags, and optional `pkg_config` packages.
`dataset.toml` maps each example to profiles. Keep a profile only when a
matching example can exercise it. Some different profiles produce identical
stripped ELF bytes for one example. The builder drops later duplicates, so
profile order keeps the baseline first and a no-op variant cannot replace it.
Profiles are retained only when they produce distinct stripped binaries for an
example.

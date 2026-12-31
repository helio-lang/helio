# Compiler architecture and bootstrap

This is the short contributor overview. For component boundaries, internal
representations, maintenance rules, and architectural history, see the
[compiler internals guide](internals/README.md) and its
[architecture decision records](internals/decisions/README.md).

Use `make helio_stage0` to build just the C seed. `make test` and the benchmark
runner use Stage 1 by default.

`./helio bootstrap-check` builds a fresh C seed. It concatenates the
`compiler/*.hlo` modules into one compilation unit, builds Stage 1 with Stage
0, and builds Stage 2 with Stage 1. All stages run the shared tests against fixed
expected stdout, exit statuses, and diagnostics. The script compares emitted C
for the compiler itself byte for byte, and compares the fixture C and
diagnostics after normalizing temporary paths. Bootstrap outputs live in a
temporary directory. The Stage 1 regression suite additionally tests local
source modules, which the C seed does not implement.

| Pass | Helio implementation in Stages 1 and 2 | Narrow runtime bindings |
| --- | --- | --- |
| Lexer and parser | Tokenization, grammar, bounds, and float-literal range validation in `compiler/lexer.hlo` and `compiler/parser.hlo`; parse state, span lookup, AST construction, and type helpers in `compiler/bridge.hlo`; source loading, overlays, NUL checks, module resolution, and parse order in `compiler/compile.hlo` | Source bytes come from the runtime I/O primitive; model-context marshalling and graph/string/handle primitives live in `runtime/helio_host.h` over Helio-owned `compiler/model.hlo` storage |
| Diagnostics | Message, caret, source-line rendering, byte-offset extraction, and request recovery delivery in `compiler/diagnostics.hlo` and `compiler/bridge.hlo` | The request-local `setjmp`/`longjmp` guard and host-failure capture in `runtime/helio_host.h` |
| Checker | Expression, statement, and block traversal in `compiler/checker.hlo`; type predicates/equality/interning, generic specialization and cloning, aggregate order, move/borrow snapshots, declaration validation, entry discovery, name/receiver/enum/match resolution, and text/collection placement analysis in `compiler/semantics.hlo`; checker bridge state and callbacks in `compiler/bridge.hlo`; shared context and model record shapes in `compiler/model.hlo`; program setup and the native intrinsic catalog in `compiler/program.hlo` | Only borrowed model-context accessors and primitive field/span/string/array operations in `runtime/helio_host.h` |
| C99 emission | Ordered AST lowering, declaration and aggregate emission, statement and control flow, temporaries, arena and stream cleanup scopes, calls, interpolation, type spelling, diagnostics, and translation-unit assembly in `compiler/codegen_c.hlo` | Generated-text stream buffer (`compiler_codegen_*`) in `runtime/helio_host.h`; the C traversal remains only in the Stage 0 bootstrap seed |
| Driver, check, and LSP | Command parsing and dispatch in `compiler/driver.hlo`; source loading, overlays, request-local checking, `helio check`, temporary files, and compiler-internal `cc` invocation in `compiler/compile.hlo`; JSON-RPC framing, document overlays, position conversion, debounced checking, and diagnostics publication in `compiler/lsp.hlo` | Bounded OS/process/temp/stdio/time functions and the internal error guard in `runtime/helio_host.h` |

Stage 0 is `helio_stage0`: the compact C seed in `stage0/` plus
`stage0/seed_parser.c`. Stage 1 (`helio`) is produced by compiling the
concatenated `compiler/*.hlo` bundle with Stage 0. Stage 2 recompiles that same
bundle with Stage 1. The order of the wildcard bundle is part of the hosted
build contract. Hosted Stages 1 and 2 compile the generated C as one
translation unit against `runtime/` only and link no `stage0/` compiler support
files. Stage 0 retains its C seed implementations for bootstrap parity until
SH5.

`compiler/model.hlo` is authoritative for the hosted compiler data model: it
defines record shapes, owns the layout table, variable-width record graph,
strings, spans, `Program`/`Source` collections, links, parser/checker runtime
state, and the typed handle registry. The narrow internal header
`runtime/helio_host.h` holds only borrowed graph/string/handle descriptors for
the active request and calls generated Helio model functions; records support
zero/wrong-kind/invalid/stale validation before access. The compiler frontend
uses byte-length inspection and borrowed slices from `runtime/helio_rt.h`.
These are compiler internals. Generated programs use the C99 runtime header and
include the math bridge when the source imports math; internal compiler builds
include `helio_host.h` instead, which itself includes `helio_rt.h`.

Interpolated results copy bytes into [explicit, iteration, function, caller or process storage](reference/concepts/string-interpolation.md).
Numeric formatting uses local C storage that stays within the generated
expression's scope. Lexical arenas own buffers created with `alloc`.

GitHub Actions runs the test suite, bootstrap parity check, and benchmarks on
Ubuntu with GCC. It also compiles and runs the emitted C
for the math demo with `-lm`.


Public intrinsic calls resolve through bundled native declarations in `stdlib/`.
The registry remains internal; unqualified public calls are rejected. Parsing
receiver nodes explicitly retain intrinsic lookup. See [qualified standard
libraries](internals/decisions/0029-qualified-standard-libraries.md). Compiler
bundling gathers and deduplicates module imports before concatenating declarations.

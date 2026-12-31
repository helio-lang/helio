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

| Pass | Helio implementation in Stages 1 and 2 | C code still linked |
| --- | --- | --- |
| Lexer | Tokenization and lexical diagnostics in `compiler/lexer.hlo` | Source file loading and NUL-byte validation |
| Parser | Declarations, local source module and standard math import syntax, types, statements, precedence-based expressions, and bounded float-literal range validation; model records, graph layout, storage, and accessors in `compiler/model.hlo` and `compiler/parser.hlo` | Module resolution, source loading and span lookup, and the shared bounded decimal conversion primitive in `runtime/helio_rt.h` |
| Diagnostics | Message, caret and source-line rendering | Span tracking and source-line extraction |
| Checker | Expression, statement and block traversal, lexical scoping, bindings and mutability, interpolation, call argument binding, defaults, array-specialization decisions, operator checks, function return paths, arena escapes/relocation, explicit slice borrow and conflict flow, and move flow in `compiler/checker.hlo`; type predicates/equality/interning, generic specialization and cloning, aggregate order, move/borrow snapshots, declaration validation, entry discovery, name/receiver/enum/match resolution, and text/collection placement analysis in `compiler/semantics.hlo`; shared context and model record shapes in `compiler/model.hlo` | Thin `compiler_check_*`/`compiler_model_*` bridge adapters over the Helio-owned model graph, builtin catalog installation, and seed-only C implementations retained until SH5 |
| C99 emission | Ordered AST lowering, declaration and aggregate emission, statement and control flow, temporaries, arena and stream cleanup scopes, calls, interpolation, type spelling, diagnostics, and translation-unit assembly in `compiler/codegen_c.hlo` | Hosted output stream bridge in `stage0/codegen.c`; the C traversal is compiled only into the Stage 0 bootstrap seed |
| Driver | Command parsing and dispatch | Request-local checking, source overlays, file I/O, native compiler and process invocation, temporary-file management, and LSP stdio transport |

The seed's C lexer and parser live in `stage0/seed_parser.c`. Stages 1 and 2
use the Helio frontend and link the C AST bridge in `stage0/parser.c`.
`compiler/model.hlo` is authoritative for the hosted compiler data model: it
defines record shapes, owns the layout table, variable-width record graph,
strings, spans, `Program`/`Source` collections, links, and the typed handle
registry, and exposes generated accessors to C. Hosted C has opaque record
types, holds only borrowed graph capabilities, and uses those accessors across
parser/checker/codegen callbacks; records support zero/wrong-kind/invalid/stale
validation before access. Stage 0 keeps compact C value records only as a
bootstrap seed, and bootstrap parity checks agreement with Helio storage. The
bootstrap frontend uses byte-length inspection and borrowed slices from
`runtime/helio_rt.h`. These are compiler internals. Generated C uses
the C99 runtime header and includes the math bridge when the source imports
math.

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

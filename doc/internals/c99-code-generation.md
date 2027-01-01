# C99 code generation

`compiler/codegen_c.hlo` performs reachability marking and the ordered AST traversal over the Helio-owned model graph, and emits declarations, aggregate layouts, return-shape typedefs, statements, control flow, temporaries, arena and stream cleanup, call lowering, trap diagnostics, and translation-unit assembly. Its helpers spell primitive type names, stable collision-free identifiers, binary/string operators, interpolation formatting/assembly, and memory calls. The traversal keeps mutable walker state in request-owned model scratch records over the graph and streams text through narrow host primitives for output, durable graph strings, and C99 hex float literals. In hosted Stages 1–2, the output stream binding lives in `runtime/helio_host.h`; `stage0/codegen.c` remains only in the Stage 0 bootstrap seed. Internal compiler builds include `helio_host.h` (which includes `helio_rt.h`); ordinary generated programs include `helio_rt.h`, and math users also include `helio_math.h`.

Reachability starts from `main`, plus the explicit internal-compiler host ABI roots declared in `runtime/helio_host.h` when `--bootstrap-compiler` is active. `pub` module visibility is not a C export and never keeps an unused imported function. Calls, specializations, defaults, node/symbol types and recursive type dependencies are followed, including recursive call cycles. Reachable functions emit in ascending stable C-name order; reachable types emit in deterministic dependency order with stable-name tie-breaking; tuple return typedefs follow the function order. Temporary and local symbol numbering reset per function, so unrelated edits do not renumber existing function bodies.

C identifiers derive from module alias (root has no component; bundled/local modules and math use their program-unique alias), declaration name and concrete generic arguments/type keys. Components escape `_` as `_0` (and other bytes as `_hxx`) so separator markers such as `_x_`, `_f_`, `_s_` and `_g_` cannot collide; type keys are recursively length-prefixed. Native runtime bindings preserve their exact ABI names, and root non-specialized `h_f_`/`h_t_`/`h_enum_` names keep their readable spelling, including the `h_f_model_*` host ABI. See [ADR 0060](decisions/0060-c99-backend-output-quality.md).

Generated runtime trap diagnostics always use logical paths: root source basename, local import paths relative to the root source directory, and `stdlib/<name>.hlo` for bundled modules, while source loading keeps physical paths. The optional `--strip-paths` CLI flag applies the same logical paths to frontend diagnostics.

Examples of deliberate lowering choices:

- `int` arithmetic uses checked `h_add`, `h_sub`, `h_mul`, `h_div`, or `h_mod` where overflow/division diagnostics are needed. CG1 retains all checked arithmetic and trap behavior; no speculative check elimination or `@unchecked` feature is added.
- Discarded assignment statements emit their store and side effects without reading the stored result back; `(void)` suppression remains for other discarded expression results. Zero initialization is omitted only for fully assigned `if`/`match` expression results and fully assigned array/struct literals.
- String `+` and interpolation use `h_concat_in` and `h_interpolate_in` for
  arena destinations. Process storage uses `h_concat` and `h_interpolate`.
  String comparisons use `h_compare`.
- Eligible text results use a leading borrowed `HArena *` in declarations,
  definitions and calls. The emitter copies borrowed text before cleanup
  and forwards destinations for direct returns. The compiler bundle keeps
  its existing bridge signatures. See [result storage](memory-model.md#result-storage).
- Private function and iteration arenas share the cleanup stack with
  explicit arenas. Only marked scopes initialize private storage.
- Arrays and structs are concrete C values; array-parameter templates are emitted after specialization. Direct collection iteration lowers to a single frozen collection temporary and an indexed C loop; fixed arrays read `.items[index]`, owned/view collections copy through `h_view_read`, and per-iteration storage cleanup covers break, continue, return, and fallthrough.
- Arena blocks call initialization and deterministic destruction; relocation
  suppresses the consumed source teardown and emits `h_arena_relocate`.
  Views/owned handles lower to runtime view values.
- Owner variables and parameters lower to nullable `HArena *` slots.
  `h_arena_take` clears the source on transfer. The cleanup stack also
  covers owner arguments while later arguments are evaluated. Borrowed
  capabilities participate in text allocation and skip destruction.
- `stream` scopes emit an `HStreamStatus` open result and an `HStream *`
  binding. Normal completion emits one `h_stream_close_result_in` call; early
  `return` and `?` cleanup walks active stream entries in LIFO order with arena
  teardown, combines close statuses, and replaces result-error returns only when
  close fails. Typed read/write/close calls lower `HStreamStatus` to concrete
  tagged results and `io.IoError`; explicit opens use `HStream *` values.
- Recoverable file, query, directory, and metadata calls lower through
  runtime result records (`HIoResult`, `HDirResult`, `HMetadataResult`) into
  concrete tagged results. Error initializers copy `operation`, `kind`,
  `message`, and host `code` by public field name; metadata success
  initializers copy `io.FileMetadata` fields by public field name, so layout
  changes stay checked without hard-coded field ordering.

The entry wrapper invokes `h_start(argc, argv)`, calls `h_f_main`, and maps an integer result with `h_status`. C output is an implementation artifact, but it is tested under strict C99 warnings. Changes here must preserve deterministic output because bootstrap compares compiler-generated C byte-for-byte across stages, including byte-identical output between the Stage 0 C seed emitter and the hosted Helio emitter. Run `./helio emit-c` for inspection, but test through `make test` and `make bootstrap-check`.

Avoid pushing user language policy into incidental C behavior. Every emitted operation must already have passed semantic checking, and generated C must not depend on non-C99 compiler extensions.

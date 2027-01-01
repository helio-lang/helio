# C99 code generation

`compiler/codegen_c.hlo` performs the ordered AST traversal over type order and metadata computed by Helio, and emits declarations, aggregate layouts, return-shape typedefs, statements, control flow, temporaries, arena and stream cleanup, call lowering, trap diagnostics, and translation-unit assembly. Its helpers spell primitive type names, binary/string operators, interpolation formatting/assembly, and memory calls. The traversal keeps mutable walker state in request-owned model scratch records over the Helio-owned graph and streams text through narrow host primitives for output, durable graph strings, and C99 hex float literals. In hosted Stages 1–2, the output stream binding lives in `runtime/helio_host.h`; `stage0/codegen.c` remains only in the Stage 0 bootstrap seed. Internal compiler builds include `helio_host.h` (which includes `helio_rt.h`); ordinary generated programs include `helio_rt.h`, and math users also include `helio_math.h`.

Examples of deliberate lowering choices:

- `int` arithmetic uses checked `h_add`, `h_sub`, `h_mul`, `h_div`, or `h_mod` where overflow/division diagnostics are needed.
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

# Bootstrap and self-hosting

`tests/bootstrap.sh` is the bootstrap oracle. It compiles a fresh C seed from
`stage0/common.c`, `semantics.c`, `check.c`, `lsp.c`, `seed_parser.c`,
`checker.c`, `codegen.c`, and `driver.c`; concatenates `compiler/*.hlo`; builds Stage 1
with Stage 0; then builds Stage 2 with Stage 1.

```text
C seed + seed parser -> Stage 0
Stage 0 + compiler bundle -> Stage 1
Stage 1 + same bundle     -> Stage 2
```

For each stage, the script emits C for the compiler bundle and runs the shared regression suite. It requires byte-identical compiler C, equal suite reports, equal fixture C/diagnostic corpus, and equal native behavior. `./helio bootstrap-check` dispatches this through the hosted CLI. Bootstrap files are made in a temporary directory and cleaned by a shell trap.

This is a fixpoint test, not evidence that all compiler operations are Helio. The hosted Stages 1 and 2 compile one generated C unit from the Helio compiler modules and include only `runtime/helio_host.h` for narrow internal runtime bindings; they link no `stage0/` compiler support files. The script reports the retained narrow C surface: borrowed model-context marshalling and model primitives, the request-local error guard, the C99 output stream, and OS/process/stdio/time bindings. Source loading, overlays, module resolution, builtin catalog setup, parser/checker bridge policy, request-local checking, temporary files, `cc` invocation, and LSP transport live in Helio (`compiler/program.hlo`, `bridge.hlo`, `compile.hlo`, and `lsp.hlo`). Float-literal validation lives in the hosted parser over the shared bounded runtime primitive; `compiler/semantics.hlo` owns the semantic/layout helpers; `compiler/codegen_c.hlo` owns ordered C99 traversal and translation-unit assembly; and `compiler/model.hlo` owns hosted record layout, fields, spans, strings, `Program` collections, runtime parser/checker state, graph/string/handle storage, and validation across callbacks. Stage 0 retains compact C value records, seed helper implementations, the seed C parser/checker/codegen, and seed check/LSP only as the bootstrap seed. SH1–SH4 are complete; SH5 tracks the remaining seed reduction and final minimal fixpoint. Bootstrap deliberately sets `HELIO_BOOTSTRAP_SEED=1`, which omits local-source-module fixtures; the normal Stage 1 `make test` run covers those separately. Preserve this explicit limitation in claims about self-hosting. The [v1.0.0 target](../../ROADMAP.md#v100-target) and [self-hosting workstream](../features.md#self-hosting-workstream) track removal of the retained Stage 0 seed.

Run bootstrap after any compiler, bridge ABI, runtime, bundle-order, or deterministic-codegen change. A byte difference is a compiler regression unless an intentional, reviewed representation change updates all stages consistently.

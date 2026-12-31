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

This is a fixpoint test, not evidence that all compiler operations are Helio. The script reports retained C: thin model-accessor and bridge adapters, the codegen output stream, builtin catalog setup, module/source loading, and process/file I/O. Float-literal validation policy lives in the hosted parser over the shared bounded runtime primitive, `compiler/semantics.hlo` owns the hosted semantic/layout helpers over the Helio-owned model graph, and `compiler/codegen_c.hlo` owns the ordered C99 traversal and translation-unit assembly. `compiler/model.hlo` owns hosted record layout, fields, spans, strings, `Program` collections, graph/string/handle storage, and validation across callbacks; hosted C has opaque record types and uses accessors over the Helio-owned graph. Stage 0 retains compact C value records, seed helper implementations, and the seed C codegen traversal only as the bootstrap seed. SH1, SH2, and SH3 are complete; SH4–SH5 track the remaining host services and seed reduction. Bootstrap deliberately sets `HELIO_BOOTSTRAP_SEED=1`, which omits local-source-module fixtures; the normal Stage 1 `make test` run covers those separately. Preserve this explicit limitation in claims about self-hosting. The [v1.0.0 target](../../ROADMAP.md#v100-target) and [self-hosting workstream](../features.md#self-hosting-workstream) track removal of this retained C compiler logic.

Run bootstrap after any compiler, bridge ABI, runtime, bundle-order, or deterministic-codegen change. A byte difference is a compiler regression unless an intentional, reviewed representation change updates all stages consistently.

# Bootstrap and self-hosting

`tests/bootstrap.sh` is the bootstrap oracle. It compiles a fresh C seed from
`stage0/common.c`, `check.c`, `lsp.c`, `seed_parser.c`, `checker.c`,
`codegen.c`, and `driver.c`; concatenates `compiler/*.hlo`; builds Stage 1
with Stage 0; then builds Stage 2 with Stage 1.

```text
C seed + seed parser -> Stage 0
Stage 0 + compiler bundle -> Stage 1
Stage 1 + same bundle     -> Stage 2
```

For each stage, the script emits C for the compiler bundle and runs the shared regression suite. It requires byte-identical compiler C, equal suite reports, equal fixture C/diagnostic corpus, and equal native behavior. `./helio bootstrap-check` dispatches this through the hosted CLI. Bootstrap files are made in a temporary directory and cleaned by a shell trap.

This is a fixpoint test, not evidence that all compiler operations are Helio. The script reports retained C: model accessor wrappers, semantic/layout helpers, float validation, type layout, ordered C99 traversal, and process/file I/O. `compiler/model.hlo` owns hosted record layout, fields, spans, strings, `Program` collections, graph/string/handle storage, and validation across callbacks; hosted C has opaque record types and uses accessors over the Helio-owned graph. Stage 0 retains compact C value records only as the bootstrap seed. SH1 is complete; SH2–SH5 track the remaining C helpers, codegen traversal, host services, and seed reduction. Bootstrap deliberately sets `HELIO_BOOTSTRAP_SEED=1`, which omits local-source-module fixtures; the normal Stage 1 `make test` run covers those separately. Preserve this explicit limitation in claims about self-hosting. The [v1.0.0 target](../../ROADMAP.md#v100-target) and [self-hosting workstream](../features.md#self-hosting-workstream) track removal of this retained C compiler logic.

Run bootstrap after any compiler, bridge ABI, runtime, bundle-order, or deterministic-codegen change. A byte difference is a compiler regression unless an intentional, reviewed representation change updates all stages consistently.

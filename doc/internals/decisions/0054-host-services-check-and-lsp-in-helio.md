# ADR 0054: Host services, checking, and LSP in Helio

**Status:** Accepted. Completes SH4; builds on
[ADR 0048](0048-authoritative-helio-compiler-records.md),
[ADR 0052](0052-semantic-and-layout-helpers-in-helio.md), and
[ADR 0053](0053-c99-emission-in-helio.md).

## Context

After SH1–SH3, the hosted compiler still linked the Stage 0 C support files for
parser/checker/model adapters, builtin catalog installation, source and module
loading, request-local checking, overlays, temporary files, process spawning
and `cc` invocation, and the stdio language server. That kept substantial
compiler policy in C and made hosted Stage 1 and Stage 2 binaries depend on
`stage0/` compiler support files.

## Decision

- Move the builtin intrinsic catalog and program initialization into
  `compiler/program.hlo`, using Helio model operations for primitive, buffer,
  tagged, stream, function, and module records.
- Move parser/checker/diagnostic bridge policy into `compiler/bridge.hlo` over
  the Helio-owned model graph. Add a private runtime-state record kind and a
  `Program` state link for parser token/line-index state and checker scope/depth
  state; keep the model layout table and storage in `compiler/model.hlo`.
- Move source loading, NUL validation, overlay canonicalization and matching,
  module resolution and duplicate/ambiguous/cycle checks, parse orchestration,
  request-local check recovery, temporary directories and files,
  compiler-internal `cc` invocation, and the `helio check` CLI into
  `compiler/compile.hlo`.
- Move LSP JSON validation/extraction, JSON-RPC framing and dispatch, document
  overlays, UTF-16/UTF-8 position conversion, debounced checking, imported/open
  document diagnostics, stale clearing, and bounded header handling into
  `compiler/lsp.hlo`.
- Keep only narrow internal runtime bindings in `runtime/helio_host.h`:
  borrowed model-context marshalling to generated Helio model functions, the
  C99 emission stream buffer, the `setjmp`/`longjmp` request error guard and
  structured diagnostic capture, and POSIX file/process/stdio/time primitives.
  These bindings are private to internal compiler builds and are not a public
  language API.
- Build hosted Stage 1 and Stage 2 as one generated C translation unit against
  `runtime/` only; do not link any `stage0/` compiler support files. Keep the
  compact Stage 0 C seed implementations for bootstrap parity until SH5.
- Use existing Helio language features only; no language feature was added.

## Consequences

- Hosted Stages 1 and 2 link no `stage0/` compiler support files. Source,
  overlay, module, check, temporary-file, process, and LSP policy is Helio
  code; C owns only narrow runtime/host services and request-error mechanics.
- Stage 0 still retains its compact C records, seed parser/checker/codegen,
  seed check/LSP, and seed driver as the bootstrap seed; SH5 remains the seed
  minimization and full hosted-fixpoint milestone.
- Compiler C, fixture C, diagnostics, overlays, check, LSP, and native behavior
  remain equivalent across Stages 0–2, as verified by `make test`,
  `make docs-check`, and `make bootstrap-check`.

# ADR 0055: Bootstrap seed subset and hosted fixpoint

**Status:** Accepted. Completes SH5 and supersedes
[ADR 0009](0009-bootstrap-parity.md). Builds on
[ADR 0054](0054-host-services-check-and-lsp-in-helio.md).

## Context

After SH1–SH4 the hosted compiler owned the data model, semantic/layout
helpers, ordered C99 emission, host services, checking, and LSP, and hosted
Stages 1 and 2 linked only `runtime/helio_host.h` plus `runtime/helio_rt.h`.
Stage 0 still built the full C compiler surface (`check.c`, `lsp.c`, overlays,
local-module loading, public CLI commands), and the bootstrap oracle set
`HELIO_BOOTSTRAP_SEED=1` to omit local-module and other hosted fixtures from
Stage 0. The host shim also retained three compiler-policy helpers:
`h_compiler_model_new`, `h_compiler_model_copy`, and
`h_compiler_codegen_line`. That made the seed broader than the compiler-build
path and weakened the claimed fixpoint coverage.

## Decision

- Define the Stage 0 bootstrap-only seed subset as one root compilation unit
  plus the bundled standard-library modules needed by `compiler/*.hlo`
  (`arena`, `array`, `buffer`, `io`, `process`, and `text`), in internal
  compiler mode only (`build`/`emit-c` with `--bootstrap-compiler`).
- Restrict the Stage 0 language surface to the syntax and semantics actually
  used by those compiler modules and bundled imports: bindings and functions
  (including defaults, named arguments, generics, and flat tuple returns),
  structs (including generic and owner/lifetime fields), arenas, owned/view
  values, fixed arrays, options/results with flat match arms, flat tuple
  destructuring, if/loop/range control flow, module-qualified calls, and the
  bundled native declarations. The seed rejects features that its inputs do
  not use: local modules, `math`/`path` imports, enums, stream scopes, `?`
  propagation, tag constructors, nested or qualified match patterns,
  collection `for` iteration, tuple assignment/literal destructuring and nested
  or mutable tuple forms, length-independent array types, generic parameter
  defaults, qualified type names, and stream API calls. Stream/option/result
  type declarations remain accepted so bundled `stdlib` modules can be
  validated.
- Enforce that subset in the seed itself: local source imports, `math`/`path`
  imports, public `build`/`emit-c`, `run`, `check`, `lsp`, and
  `bootstrap-check` are rejected. Delete the unneeded Stage 0 C policy and
  services (`stage0/check.c`, `stage0/lsp.c`, `stage0/parser.c`, and
  `stage0/semantics.c`) and replace source loading with the compact
  `stage0/seed_compile.c` bootstrap path. Remove dead hosted-only adapters and
  unused C language policy from the remaining seed files.
- Add `tests/seed-subset.sh` as the executable enforcement gate: compiler
  modules must import only the seed's bundled subset, the runtime shim must not
  retain the removed policy helpers, the seed must accept the bundled imports,
  and the seed binary must reject hosted commands, public builds, local
  modules, unsupported imports, and focused negative examples of every
  rejected language feature above.
- Move model allocation, handle growth, origin ownership, and record-copy
  policy into `compiler/context.hlo` over narrow context primitives in
  `runtime/helio_host.h`; move output-line indentation policy into
  `compiler/codegen_c.hlo`.
- Keep only narrow bindings in `runtime/helio_host.h`: borrowed model-context
  storage/marshalling primitives, the request-local error guard, the C99 output
  stream buffer, and OS/process/stdio/time services. No independent compiler
  semantic, lowering, editor, or CLI policy remains there.
- Replace ADR 0009's Stage 0–2 full-suite parity with the stronger hosted
  fixpoint contract: Stages 1 and 2 must emit byte-identical compiler C, agree
  on fixture C and diagnostics, and pass the complete hosted regression suite,
  including local source modules, `helio check`, and LSP. Stage 0 must build
  Stage 1 and still emit byte-identical compiler C for the bootstrap bundle,
  but is no longer required to run the full language suite. Remove the
  `HELIO_BOOTSTRAP_SEED` omissions from `tests/`.
- Add `tests/host-shim.sh` as a machine check of the retained hosted C
  surface: `runtime/helio_host.h` must match exact reviewed allowlists for its
  inline helpers and Helio-owned model/check declarations, and emitted hosted
  compiler C must include only `helio_host.h` and preprocess to only
  `runtime/helio_host.h` and `runtime/helio_rt.h`. This verifies the C header
  and include/dependency boundary; it does not re-audit Helio module semantics,
  which remain verified by the Stage 1–2 fixpoint and hosted suite.

## Rationale

The seed exists only to build Stage 1; the hosted compiler is the product and
the source of truth for the full language and tooling surface. Restricting the
seed makes its responsibility reviewable and prevents dead C policy from
silently diverging. Testing full hosted parity across Stages 1–2 proves the
fixpoint where the complete compiler behavior actually lives.

## Consequences

- `make test`, `make docs-check`, and `make bootstrap-check` verify the seed
  subset gate and full hosted Stage 1–2 parity, including local modules, check,
  and LSP.
- Bootstrap output reports the seed subset, byte-identical compiler C,
  full-suite hosted agreement, and the machine-verified retained host/C
  surface (with its semantic-verification limit stated explicitly).
- Stage 0 remains a C bootstrap seed for the compiler-build subset; changing
  that subset requires updating the seed, `tests/seed-subset.sh`, and the
  bootstrap documentation. ADR 0009 is retained as historical context for its
  original Stage 0–2 full-suite parity rule.

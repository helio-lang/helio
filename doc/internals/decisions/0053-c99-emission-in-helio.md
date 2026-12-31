# ADR 0053: C99 emission in Helio

**Status:** Accepted. Completes SH3; builds on
[ADR 0048](0048-authoritative-helio-compiler-records.md) and
[ADR 0052](0052-semantic-and-layout-helpers-in-helio.md).

## Context

After SH1 and SH2, the hosted compiler owned its records, semantic policy,
and layout placement in Helio, but ordered C99 emission still lived in
`stage0/codegen.c` as a C traversal with a handful of Helio spelling helpers.
That left declaration ordering, control-flow lowering, cleanup scopes, calls,
and translation-unit assembly outside Helio and made hosted stages depend on a
C code-generation traversal.

## Decision

- Move the complete ordered C99 traversal into `compiler/codegen_c.hlo` over
  the Helio-owned model graph: type and aggregate declarations, return-shape
  typedefs, function declarations and bodies, statements and control flow,
  temporaries, arena and stream cleanup scopes, calls and builtin lowering,
  interpolation, trap diagnostic rendering, and translation-unit assembly.
- Keep walker state (program/function handles, indentation, loop targets,
  cleanup scope chains, tuple/match lists, and argument bindings) in
  request-owned model scratch records so Helio value structs and non-owning
  string values do not change traversal semantics.
- Expose only narrow host bridge primitives needed by the Helio emitter:
  streamed output append/line primitives, a durable model-string copy for
  request-lifetime text stored in graph scratch records, and C99 hex float
  literal spelling over the shared bounded runtime conversion primitive.
  Diagnostics continue through the existing Helio diagnostic renderer.
- Keep `stage0/codegen.c` in hosted builds as a thin output bridge and
  `generate` adapter calling the generated Helio entry point. Confine the
  original C traversal to the Stage 0 bootstrap seed under
  `HELIO_HOSTED` exclusion until SH5 removes seed redundancy.
- Preserve byte-identical compiler C, fixture C, diagnostics, placement
  reports, and native behavior across Stages 0–2, and add focused SH3 emission
  regression coverage.

## Consequences

- Hosted Stages 1–2 no longer use a C code-generation traversal; lowering
  policy is Helio code over the model graph.
- Stage 0 retains the compact C traversal only as the bootstrap seed, matching
  the Stage 0 semantic/parser seed boundary until SH5.
- SH4–SH5 still cover module/source loading, request-local checking/LSP
  transport, host/file/process services, minimal-seed reduction, and proving
  the final hosted fixpoint.

# ADR 0052: Semantic and layout helpers in Helio

**Status:** Accepted. Completes SH2; preserves the float-literal policy from
[ADR 0051](0051-bounded-float-literal-validation.md).

## Context

SH1 made `compiler/model.hlo` authoritative for hosted compiler records, but
the hosted checker still relied on C code for type interning and predicates,
generic specialization and cloning, aggregate ordering, move and borrow
snapshots, declaration validation, entry discovery, name/enum/match
resolution, and automatic text/collection placement analysis. The hosted C
seed needed those same algorithms, so the seed implementations had to remain
available until the SH5 seed reduction without remaining linked policy in
hosted builds.

## Decision

- Add `compiler/semantics.hlo` as the Helio home for type predicates, equality,
  and interning; generic specialization and quote/clone behavior; aggregate
  type ordering and owner/lifetime validation; move snapshots and request-local
  borrow frames; declaration validation, native declaration validation, and
  entry discovery; receiver/name/enum/nested-match resolution; and the text and
  collection placement analysis.
- Expose narrow `compiler_model_*` bridge primitives that only validate handles
  and create/copy records or read/write integer, string, span, and array fields
  and report diagnostics/placement lines over the Helio-owned graph. Semantic
  policy stays out of these primitives.
- Extend the model layout with `Program` borrow head/frame fields and an
  internal `REC_STORAGE_PLAN` record kind used by the placement analysis, and
  update `compiler/model.hlo` and `stage0/helio.h` together while preserving
  the existing field keys and layout width.
- Keep hosted C as thin adapters: `stage0/semantics.c` forwards provider entry
  points to Helio, and `compiler_check_*` bridges validate handles and invoke
  Helio helpers. Stage 0 retains the compact C record and helper
  implementations under `HELIO_HOSTED` exclusion until SH5.
- Preserve source identity and diagnostics by passing source handles and span
  coordinates through the model graph and using the existing error formatting
  and caret renderer. Keep Stage 0–2 emitted C, diagnostics, placement reports,
  and native behavior identical.

## Consequences

- Hosted semantic/layout policy is Helio code over the model graph; C no longer
  implements type/generic/placement/declaration/move-snapshot helpers in hosted
  builds.
- Float-literal validation remains in `compiler/parser.hlo` over the bounded
  runtime conversion primitive from ADR 0051.
- Generated native programs and diagnostics are unchanged; focused regression
  tests and placement/bootstrap parity cover the migrated helpers.
- SH3–SH5 still cover ordered C99 emission, host/module services and LSP/check
  ownership, and minimizing/removing the Stage 0 seed implementations.

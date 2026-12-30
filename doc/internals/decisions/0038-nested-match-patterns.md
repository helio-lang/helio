# ADR 0038: Nested tagged match patterns

**Status:** Accepted

## Context

`match` previously inspected one tagged level. Callers handling
`io.stream_read_line(input)` (`result[option[string], io.IoError]`) needed a
nested `match` inside the `ok` arm to distinguish a line, end of input, and a
read error. The [P1 design record](../nested-match-patterns-proposal.md)
proposed recursive patterns over consecutive `option` and `result` payloads.
The design gate required exhaustive, non-overlapping coverage of the tagged
tree, payload type checks at each level, preserved match result types, moves,
and scoped escape checks, and no general `defer` statement. Stream cleanup is
owned by the existing [`stream` scope](../../reference/keywords/stream.md).

## Decision

Extend match arms with recursive payload patterns:

```text
MatchArm       := VariantPattern Block
VariantPattern := some(PayloadPattern) | none
                | ok(PayloadPattern) | err(PayloadPattern)
PayloadPattern := name | VariantPattern
```

The outer pattern must be a variant of the matched `option` or `result`. A
nested variant pattern is legal only when the containing payload is the
matching tagged type; a payload name binds the entire payload at that depth.
Wildcards, guards, tuple/struct destructuring, and alternate patterns are not
added. Existing one-level arms remain valid.

The match subject is evaluated once. Lowering inspects only the active variant
at each level and never evaluates another expression for a nested pattern.
Coverage is recursive over the tagged-value tree: every outcome must be covered
once. For example, `ok(some(x))`, `ok(none)`, and `err(e)` cover
`result[option[T], E]`; `ok(inner)` covers both `ok` outcomes and therefore
overlaps with either nested `ok` arm. Arm order does not change coverage.

Stage 0 and the hosted parser represent nested payload patterns as a recursive
pattern node below each arm. The shared checker validates constructors against
each payload type, rejects overlaps pairwise, and reports missing paths before
C generation. Nested bindings are declared in the arm scope with the payload
type and origin depth; move snapshots take the union across every continuing
arm so a move in any reachable arm carries past the match while moves in
stopping arms do not, and text/ownership planning visits nested bindings. C99 lowering compiles the
validated tree into nested tag branches and binds only the active payload.
Invalid variants, missing bindings, unexpected payloads, overlaps, and missing
nested branches produce diagnostics at the relevant pattern span.

## Gate evidence

Positive regressions in `tests/nested-match.sh` cover nested
`result[option[T], E]` and `option[result[T, E]]`, deeper nesting, match
expressions, arm-order independence, one-level compatibility, single subject
evaluation, nested binding types and scopes, owned-handle moves, text
lifetimes, scoped view escape checks, and nested patterns over
`io.stream_read_line` without adding `defer`. Negative regressions cover
missing nested arms, `ok(inner)` overlap with nested arms, duplicate cases,
wrong constructor types, `none` payload syntax, missing payload syntax,
malformed empty payloads, type mismatches, out-of-scope bindings, moved
subjects and payloads, and escape errors.

## Consequences

The canonical contract is [`match`](../../reference/keywords/match.md). The
cookbook teaches nested patterns in chapter 04A and the scoped-stream case in
chapter 04B, with the runnable example
`doc/examples/recoverable-errors/nested_match_patterns.hlo`. Editor grammar
highlights nested variant names and bindings. When every error should
propagate unchanged, `?` followed by a one-level match remains shorter.

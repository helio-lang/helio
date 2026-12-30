# ADR 0036: Explicit full-view slices without implicit call conversion

**Status:** Accepted, supersedes [ADR 0034](0034-automatic-full-view-borrows.md)

## Context

ADR 0034 made `owned[T]` array arguments automatically borrow as full
read-only views at `view[T]` call parameters. That hid view creation inside
call checking, required special matching in generic and explicit type-argument
resolution, and left full views implicit while subranges used an explicit
`array.slice`. The revision keeps ownership transfers visible and gives full
views a dedicated source form without a hidden call conversion.

## Decision

`array.slice(source)` creates a full read-only view of `source`. It is
equivalent in result to `array.slice(source, 0, source.len)`, but evaluates
`source` exactly once. `source` may be an `owned[T]` array or an existing
`view[T]`; the owner is not moved and remains usable, and no elements are
copied. The existing three-argument `array.slice(source, start, end)` form
remains supported. The full-view form rejects fixed-size arrays and buffer
handles, so buffers keep their explicit handle APIs.

Automatic `owned[T]` to `view[T]` conversion is removed from all call
arguments, including generic `view[T]` parameters and explicit type-argument
calls. A direct owned array argument where a `view[T]` parameter is expected is
rejected with a type-mismatch diagnostic that suggests `array.slice(...)`.
Owned parameters still move their argument, existing view arguments still
pass, and a bare generic parameter inferred as `owned[U]` still consumes the
handle. Buffers are not converted.

Arguments continue to evaluate once in source order. An explicit slice in a
call argument borrows its owned source for the remainder of that call's
argument evaluation, and a slice's own index arguments evaluate within the
same source-order borrow rule. Multiple read-only borrows of the same owner
are allowed. Moving the owner, growing or popping it, or assigning through it
while such a borrow is active is rejected with the existing borrow-conflict
diagnostics. The borrow ends after the enclosing call; the resulting view
retains the existing arena provenance, escape, return, and growth-snapshot
rules. If a mutation is evaluated before a later slice in the same call, the
later slice observes the updated state.

Stage 0 and the hosted checker implement the same argument acceptance,
actionable diagnostic, full-slice checking, and explicit-slice borrow tracking.
The hosted checker asks the shared C checker whether a borrow frame is already
active via `compiler_check_borrow_active`; the matching and borrow state remain
C-owned. The full-view form lowers through the existing `h_view_slice` memory
call with a frozen source temporary, start `0`, and the temporary's captured
length. No new runtime representation, buffer conversion, allocation, or
element copy is added.

## Consequences

Readers write an explicit `array.slice(source)` when a function needs the whole
array as a view, and the compiler points direct owned-to-view call mistakes at
that form. Moves remain explicit and visible. The earlier automatic-conversion
contract in ADR 0034 remains historical record only; the canonical contract is
[views](../../reference/concepts/views.md#full-view-slices), with the runnable
[full-view slices example](../../examples/memory/full_view_slices.hlo).

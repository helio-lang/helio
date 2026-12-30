# ADR 0040: Text leaves in multiple-return shapes

**Status:** Accepted; extends [ADR 0025](0025-syntax-only-multiple-returns.md)

## Context

ADR 0025 introduced signature-only return shapes with one C99 result struct
per concrete shape and limited leaves to `int`, `float`, and `bool`. Returning
text in a multiple result must preserve the language's existing caller-storage
and arena-escape rules without turning tuples into first-class values or
introducing a collector.

## Decision

Allow concrete `string` leaves in a return shape. A shape containing any string
leaf is text-bearing and uses the same leading borrowed `h_result_text`
destination as an ordinary string result. Its C result struct keeps flat
depth-first `fN` fields, and the shape mangling records `s` for each string
leaf.

Return literal leaves are storage-planned with the caller destination: direct
concatenation and interpolation build there, while a returned parameter,
binding, field, element, or slice is copied into it before any arena teardown.
A direct `return other();` forwarding call passes the destination through.
For a destructuring call, the checker joins the text demand of every string
target and wildcard into one destination for the whole tuple result, selecting
function, iteration, caller-result, or process storage consistently with
scalar string results. Retaining uses therefore keep process storage.

The checker also applies escape checks to each return-shape leaf so temporary
text built inside an explicit arena cannot leave through multiple returns.
An explicit `in arena` contract remains limited to scalar string and scoped
return types; resource and view leaves remain deferred to T3–T5.

## Consequences

Text return shapes behave like ordinary returned text while keeping tuple
syntax structural and the result ABI value-based. One destination covers every
string leaf in a result, so a retained leaf can make sibling string leaves use
process storage conservatively. Both seed and hosted parsers accept string
leaves, both checkers share escape validation, the C storage planner owns
placement, and Stage 0–2 emit identical C and diagnostics. See the
[public contract](../../reference/concepts/tuple-assignment.md).

# ADR 0034: Automatic read-only full-view borrows

**Status:** Superseded by [ADR 0036](0036-explicit-full-view-slices.md)

## Context

The H2 design gate in the
[human ergonomics plan](../human-ergonomics-plan.md) addressed the ceremony of
passing an `owned[T]` array to a helper that only reads it. Without a borrow,
the caller had to create an explicit full-length slice or move the handle.
The slice needed checked conversion rules that preserved ownership transfers,
arena provenance, evaluation order, and diagnostics in both compiler stages.

## Decision

At a call argument whose parameter resolves to `view[T]` for an array element
type `T`, an `owned[T]` argument is borrowed as a read-only full-length view of
the owner's current storage. The conversion applies only when the argument and
parameter are arrays (not buffers) with matching element types after generic
binding. The owner is not moved and remains usable after the call. No new C
representation or runtime slice call is needed because both types lower to
`HView`; the call passes that descriptor value with its current length.

Conversion rules are deliberately narrow:

- `owned[T]` parameters still move their argument.
- Fixed-size arrays, length-independent `[T]` parameter specialization, and
  buffers do not participate in the conversion. A `view[buffer]` parameter
  rejects an `owned[buffer]` argument; buffer built-ins retain their explicit
  borrowing interface.
- Bindings, assignments, returns, struct fields, array elements, and tagged
  payloads do not perform the conversion. Use an explicit `array.slice` view
  for a subrange or saved view.
- A generic function may declare scoped parameters with generic elements
  (`view[T]` and `owned[T]`). An owned array passed to `view[T]` binds `T` to
  its element type; an explicit `view[U]` type argument also borrows. A bare
  generic parameter inferred as `owned[U]` still moves the handle.
  Length-specialized calls continue to specialize only fixed-array arguments
  and combine normally with generic view parameters.
- Generic scoped results remain unsupported and are rejected at declaration.

The borrow lasts only for the call. It preserves the caller's arena identity
and does not give the callee a way to return or store the view. Explicit
`in arena_parameter` return contracts remain unchanged: a function cannot
return an input view by naming an arena, and a returned view must come from
storage associated with that arena. Existing explicit slices and `in` return
provenance retain their behavior.

Arguments evaluate once in source order, as before, and a borrow captures the
owner length at its argument's evaluation point. Borrows are tracked as active
while later arguments of the same call evaluate. Multiple read-only borrows of
the same owner are allowed. Moving the owner, growing or popping it, or
assigning to it while an earlier same-call borrow is active is rejected with a
borrow-conflict diagnostic. A mutation evaluated before a later borrow is
allowed, and that view observes the updated state. Named arguments follow the
same source-order rule.

## Consequences

Common read-only array helpers no longer require an explicit full-length
slice, and callers keep ownership without hidden copies or allocations. Moves
stay explicit and visible: only `owned[T]` parameters consume a handle.
Existing explicit `view[T]` code and `array.slice` subranges are unaffected.

Stage 0 and the hosted checker implement the same matching, borrow tracking,
conflict checks, and diagnostics through shared C helper state and hosted
bridge calls. Bootstrap parity verifies generated C, diagnostics, and native
behavior. The canonical contract lives in
[views](../../reference/concepts/views.md#full-view-slices), with
the runnable
[full-view slices example](../../examples/memory/full_view_slices.hlo).
Buffers remain a separate design question.

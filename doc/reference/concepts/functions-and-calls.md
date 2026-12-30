# Functions and calls

Functions are top-level [`func`](../keywords/func.md) declarations. Calls use
positional arguments followed by optional named arguments. Defaults are
constant expressions checked where declared; explicit arguments run once in
source order and omitted defaults then run in parameter order. Native builtins
accept positional arguments only.

Default expressions cannot call functions, capture other parameters or local
bindings, or contain side effects. They may use primitive and aggregate
literals, operators, indexing, field access, interpolation, and conditionals
with expression-only branches. Usual bounds and arithmetic checks apply when
the default is evaluated at the call site.

Callers automatically provide [storage for ordinary text results](string-interpolation.md#returned-text).
They also supply storage for [fresh arrays and byte buffers](arenas-and-lifetimes.md#returning-fresh-owned-collections).
This requires no extra source argument. Explicit arena parameters and
associated return contracts retain their declared meaning.

See the [named/default argument example](../../examples/functions/named_and_default_arguments.hlo).

Functions can also return [multiple results](tuple-assignment.md), including
`string` leaves, with a nested return shape. A caller destructures the whole
call and supplies one result destination for any string leaves according to
their use. A matching function forwards the shape and destination with
`return other();`.

## Read-only array views

Pass `view[T]` values to `view[T]` parameters; create one explicitly with
[`array.slice`](../builtins/slice.md), using `array.slice(owner)` for a full
read-only view or the three-argument form for a subrange. There is no
automatic `owned[T]` to `view[T]` conversion at call arguments: a direct owned
argument to a `view[T]` parameter is rejected with a diagnostic suggesting
`array.slice(...)`. This rule covers concrete `view[T]` parameters, generic
`view[T]` parameters, and explicit type-argument calls such as
`read[view[int]]`. Passing an argument to an `owned[T]` parameter
still moves it, existing view arguments pass normally, and a bare generic
parameter inferred as `owned[T]` still consumes the handle. Buffers keep
their explicit handle APIs and are not converted to views.

Arguments are evaluated once in source order. If an argument contains an
explicit `array.slice` of an owned binding, that borrow remains active while
later arguments of the same call evaluate: a later move or mutation of the
owner is rejected, while multiple read-only slices or views are allowed. A
mutation evaluated before a later slice is allowed, and that view sees the
updated state. The borrow ends with the call and does not extend the owner's
arena lifetime or permit returning the view. See
[views](views.md#full-view-slices) for the complete contract and
[full-view slices](../../examples/memory/full_view_slices.hlo).

## Receiver calls

Concrete read-only text operations support receiver notation as an alternative
to their qualified functions. `value.byte(index)` matches
`text.text_byte(value, index)`, and `value.slice(start, end)` matches
`text.text_slice(value, start, end)`. The receiver is any string expression; it
is evaluated once, before explicit arguments are evaluated left to right.
Explicit arguments are positional only. The operations are read-only, so they
work on both `val` and `var` string bindings.

The byte and slice forms require parentheses. Writing `value.byte` or
`value.slice` without a call is ordinary member access, not a receiver call.
Receiver calls do not require `import text;` and do not add unqualified
functions; the qualified forms still require their import. A local binding
named `text` or `array` works as a string receiver, so
`val array = "ABC"; array.slice(0, 2)` slices that local string. Without such a
binding, `array.slice(source)` and `array.slice(buffer, start, end)` remain
qualified array-library calls and still require `import array;`; imported
local module basenames keep qualified-call precedence. The receiver-based parsing forms `value.parse_int`,
`value.parse_int()`, and `value.parse_float` remain available with their
existing rules.

User-defined extensions, chaining, mutating or consuming receivers, and
collection receiver forms are not implemented yet. Keep using qualified
functions for those operations. See the [extension backlog](../../features.md#extensions),
[byte access](../builtins/text-byte.md), and [slicing](../builtins/text-slice.md).

## Generic functions

A function may declare up to eight type parameters after its name:
`func identity[T](value: T) -> T { value; }`. Callers may put `[int]` after
`identity` to select its type, or let the compiler infer it from values, including through fixed
arrays (`[T; 2]` and length-independent `[T]`), `option[T]`, `result[T, E]`,
and [generic value structs](../types/structs.md#generic-value-structs).
Repeated uses of the same parameter must match exactly. Explicit arguments
must agree with inferred arguments. Trailing type parameters may have concrete
defaults, such as `func choose[T = int](value: T) -> T`. A default applies only
when the argument cannot be inferred. A type parameter used only in a return
type needs an explicit argument or a default. Type parameters may also appear
in return types and local annotations through these value forms.

Each distinct concrete parameter tuple creates one checked function body and
one deterministic C99 specialization. Recursive calls can reuse a signature.
The compiler rejects more than 128 specializations of one function. Type
parameters accept copyable values, move-only arena owners and owner structs.
Scoped `owned[T]` and `view[T]` handles may be type arguments when the generic
parameter does not appear in the function result. An explicit `array.slice(owner)` view passed to a
generic `view[T]` parameter binds `T` to its element type; an explicit
`view[U]` type argument accepts a view value, while passing the owned array
directly is rejected with a diagnostic suggesting `array.slice(...)`. A bare
type parameter inferred as `owned[U]` moves the handle, and views remain
scoped to their arena. Owner values also move, so their
original bindings cannot be reused. `void` and arena capabilities are excluded.
Generic scoped parameters may use a generic element (`view[T]` and `owned[T]`),
with specialized call checking. Generic functions cannot return a scoped
type parameter or generic scoped type, and cannot use a scoped type as a
generic parameter default. The checker checks operations in the body for each
concrete type, so an operation valid for one specialization can fail for
another at compile time. There is no declared constraint syntax yet.

See [generic identity and recursion](../../examples/functions/generic_identity.hlo)
and [nested generic types](../../examples/functions/generic_nested_types.hlo),
[explicit arguments and defaults](../../examples/functions/generic_explicit_defaults.hlo),
and [owner transfer](../../examples/functions/generic_owner.hlo).

## Example

The first call uses the default and prints `5`. The second overrides `step` by name and prints `7`.

```helio
import io;

func advance(n: int, step: int = 1) -> int {
    n + step;
}

func main() {
    io.println(advance(4));
    io.println(advance(4, step: 3));
}
```

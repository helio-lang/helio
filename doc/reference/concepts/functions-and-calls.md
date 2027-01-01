# Functions and calls

Functions are top-level [`func`](../keywords/func.md) declarations. Calls use
positional arguments followed by optional named arguments. Defaults are
constant expressions checked where declared; explicit arguments run once in
source order and omitted defaults then run in parameter order. Native builtins
accept positional arguments only.

Functions also carry compile-time [effect contracts](effect-contracts.md):
arguments and omitted defaults are checked normally, default expressions stay
constant and effect-free, and generic specializations inherit the template's
declared effects. Default expressions cannot call functions, capture other
parameters or local bindings, or contain side effects. They may use primitive and aggregate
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

Built-in operations support receiver notation as an alternative to their
qualified functions. The receiver expression is evaluated once. Explicit
arguments, where supported, are positional and evaluated left to right after
the receiver.

### Explicit-argument receiver calls

`value.byte(index)` matches `text.byte(value, index)`, and
`value.slice(start, end)` matches `text.slice(value, start, end)`. The
receiver is any string expression and both operations are read-only, so `val`
and `var` string bindings work. The byte and slice forms require parentheses;
writing `value.byte` or `value.slice` without a call remains ordinary member
access and is an unknown field on a string. Receiver calls do not require
`import text;`, do not add unqualified functions, and leave the qualified forms
unchanged.

### Zero-argument receiver calls

Parentheses may be omitted when an operation has no explicit arguments.
`value.member` and `value.member()` are equivalent calls in both cases; the
receiver is evaluated once and is not a function reference. Built-in
zero-argument receiver operations are:

| Receiver | Receiver call | Equivalent qualified call |
| --- | --- | --- |
| `string` | `value.parse_int`, `value.parse_int()` | `text.parse_int(value)` |
| `string` | `value.parse_float`, `value.parse_float()` | `text.parse_float(value)` |
| `owned[T]` array | `values.capacity`, `values.capacity()` | `array.capacity(values)` |
| `var` `owned[T]` array | `values.pop`, `values.pop()` | `array.pop(values)` |
| `owned[buffer]` | `value.len`, `value.len()` | `buffer.len(value)` |
| `owned[buffer]` | `value.capacity`, `value.capacity()` | `buffer.capacity(value)` |
| `owned[buffer]` | `value.string`, `value.string()` | `buffer.string(value)` |
| `owned[buffer]` | `value.clear`, `value.clear()` | `buffer.clear(value)` |
| `owned[buffer]` | `value.pop`, `value.pop()` | `buffer.pop(value)` |
| `int` / `float` | `value.abs`, `value.abs()` | `math.abs_int(value)` / `math.fabs(value)` |
| `int` | `value.isqrt`, `value.isqrt()` | `math.isqrt(value)` |
| `float` | `value.to_int`, `value.to_int()` | `math.to_int(value)` |
| `int` | `value.to_float`, `value.to_float()` | `math.to_float(value)` |
| `float` | `value.sqrt`, `value.sqrt()` | `math.sqrt(value)` |
| `float` | `value.floor`, `value.floor()` | `math.floor(value)` |
| `float` | `value.ceil`, `value.ceil()` | `math.ceil(value)` |
| `float` | `value.round`, `value.round()` | `math.round(value)` |
| `float` | `value.sin`, `value.sin()` | `math.sin(value)` |
| `float` | `value.cos`, `value.cos()` | `math.cos(value)` |

Zero-argument receiver calls do not require the corresponding library import,
and they do not make unqualified `parse_int`, `sqrt`, `pop`, or other names
available. The qualified forms still require their imports. The operation is
selected statically from the receiver type and member name. A wrong receiver
type, a wrong argument count, or an unsupported member is rejected before C
compilation. `array.pop`/`.pop()` mutates, so it requires a mutable `var`
binding just like `array.pop`; `.capacity` reads without moving the
owner. Buffer receiver operations borrow the move-only handle, so they work on
both `val` and `var` buffer bindings.

String and fixed/owned arrays keep `.len` as the built-in length field; byte
buffers use `.len`/`.len()` as the `buffer.len` operation. Ordinary struct
fields take precedence for parenthesis-free spelling: if a struct has a field
named `capacity`, `value.capacity` reads the field and `value.capacity()` is a
receiver call attempt on that value. The parsing names `.parse_int` and
`.parse_float` continue to select their built-ins even without parentheses.
Zero-argument receiver syntax does not support explicit arguments; for example
`values.pop(1)` and `value.sqrt(1.0)` are rejected.

A local binding named `text` or `array` works as a receiver, so
`val array = "ABC"; array.slice(0, 2)` slices that local string. For a local
binding named `text`, one explicit argument to `text.byte(...)` or two to
`text.slice(...)` selects the receiver; the two-argument `text.byte(value,
index)` and three-argument `text.slice(value, start, end)` forms remain
qualified `text` calls. Without a local binding named `array`,
`array.slice(source)` and `array.slice(source, start, end)` remain qualified
array-library calls and still require `import array;`; imported local module
basenames keep qualified-call precedence.

User-defined extension declarations, generic receivers, explicit-argument
collection operations, chaining, consuming receivers, and allocation through
receiver syntax are not implemented yet. Keep using qualified functions for
those operations. See the [extension backlog](../../features.md#extensions),
[byte access](../builtins/text-byte.md), and
[slicing](../builtins/text-slice.md).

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

@uses console
func main() {
    io.println(advance(4));
    io.println(advance(4, step: 3));
}
```

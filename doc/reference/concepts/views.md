# Views

A `view[T]` is a read-only, copyable window over arena-backed storage. Create
one with `slice`. It sees mutations through a writable owner, but cannot write
itself and cannot escape the backing arena's lifetime.

Slices retain their original storage and length across [array growth](../builtins/array-push.md).

A slice of an [automatic local array](../types/scoped-handles.md#automatic-local-storage)
can outlive an inner arena block within the function. It cannot be returned.

Saving a slice or subslice in an outer loop keeps the backing array in
that outer iteration. Moving the owner or growing the array does not
invalidate the saved slice. See [nested loops](../../examples/memory/iteration-collections.hlo).

Reading a string through a view saves its current value. The saved text
can outlive the array, even when a later write changes what the view sees.
See [saving a label](../../examples/memory/collection-text.hlo).

## Automatic full-view borrows

When an `owned[T]` array is passed directly to a parameter declared as
`view[T]` (after generic specialization), the call automatically creates a
read-only full-length view of the owner. The owner is not moved and remains
usable after the call. The view covers the owner's current length at the
argument's evaluation point; no elements are copied and no `slice` call or
temporary array is created.

```helio
import array;
import io;

func total(values: view[int]) -> int {
    var sum = 0;
    for i in 0..values.len { sum += values[i]; }
    sum;
}

func main() {
    val values = array.alloc(3, 7);
    io.println(total(values));
    io.println(total(values));
    io.println(values[0]);
}
```

This prints `21`, `21`, and `7`. Use explicit
[`slice`](../builtins/slice.md) when a function needs a subrange or when a
view must be stored in a binding.

The conversion follows these exact rules:

- It applies only to array `owned[T]` arguments passed to a `view[T]`
  parameter with the same element type. It does not apply to bindings,
  assignments, returns, struct fields, array elements, tagged payloads, or
  fixed-size arrays. A generic parameter `T` inferred as `owned[U]` still
  consumes the argument; an explicit type argument `view[U]`, or a declared
  `view[T]` parameter, enables the borrow. Length-specialized `[T]` parameters
  accept only fixed arrays.
- Passing an argument to an `owned[T]` parameter still transfers ownership and
  leaves the caller's binding moved. Mutating operations remain explicit and
  require a mutable owner.
- Buffers are not covered by this array conversion. Use an explicit
  `owned[buffer]` parameter and the buffer built-ins; passing `owned[buffer]`
  to `view[buffer]` is rejected.
- Arguments still evaluate once in source order, including named arguments,
  and the borrow uses that argument's value at its evaluation point.
  Borrowing the same owner for multiple read-only view parameters is allowed,
  and explicit slices may alias the same storage.
- If an earlier argument of a call borrows an owner, a later argument of the
  same call cannot move or mutate that owner. Moving after the borrow is
  rejected with `cannot move an owned handle while it is borrowed`; array
  growth, popping, or assignment through the owner is rejected with
  `cannot mutate an owned array while it is borrowed`. A mutation evaluated
  before a later borrow is allowed, and the view then sees the updated state.
- The borrow lasts only for the call. It preserves the caller's arena identity
  but does not let the callee return or store the view. A function returning a
  `view[T]` still needs an explicit `in` arena contract, and an input view
  parameter cannot satisfy that contract by itself. Moving the owner after the
  call does not invalidate the call-time view inside the callee, and the
  owner's arena still governs storage.
- A conditional or `match` expression that selects an existing owner evaluates
  its branch as an owned value and moves that branch's binding. Bind the chosen
  owner first when it must remain usable after the call.

See [automatic view borrows](../../examples/memory/automatic_view_borrows.hlo)
and [view and borrow reference checks](../builtins/slice.md#example).

## Example

The interval `[1, 3)` covers indices 1 and 2. Index 0 of the view refers to index 1 of the owner. Updating that slot through the owner makes this print `9`.

```helio
import array;
import io;

func main() {
    var values = array.alloc(3, 0);
    val tail: view[int] = array.slice(values, 1, 3);
    values[1] = 9;
    io.println(tail[0]);
}
```

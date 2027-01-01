# Views

A `view[T]` is a read-only, copyable window over arena-backed storage. Create
one with `array.slice(source)` for the full current storage or
`array.slice(source, start, end)` for a subrange. It sees mutations through a
writable owner, but cannot write itself and cannot escape the backing arena's
lifetime.

Slices retain their original storage and length across [array growth](../builtins/array-push.md).

A slice of an [automatic local array](../types/scoped-handles.md#automatic-local-storage)
can outlive an inner arena block within the function. It cannot be returned.

A view can be iterated directly with `for value in view { ... }`. The view
expression evaluates once, elements are bound immutably in index order, and
the view itself remains read-only. When the collection expression is itself an
`array.slice(...)` call, its named owned source stays borrowed for the loop
body, so moving or mutating that owner during the loop is rejected. Iterating a
saved named view alias does not extend the slice call's borrow: owner updates
remain allowed under the view rules, and the saved view keeps its length and
backing storage across growth. See [`for`](../keywords/for.md).

Saving a slice or subslice in an outer loop keeps the backing array in
that outer iteration. Moving the owner or growing the array does not
invalidate the saved slice. See [nested loops](../../examples/memory/iteration-collections.hlo).

Reading a string through a view saves its current value. The saved text
can outlive the array, even when a later write changes what the view sees.
See [saving a label](../../examples/memory/collection-text.hlo).

## Full-view slices

`array.slice(source)` returns a read-only view over all of `source` at that
evaluation point. It is equivalent in result to
`array.slice(source, 0, source.len)`, but evaluates `source` exactly once.
`source` may be an `owned[T]` array or an existing `view[T]`; the owner is not
moved and remains usable afterward. No elements are copied, and no temporary
array or new backing buffer is allocated.

```helio
import array;
import io;

func total(values: view[int]) -> int {
    var sum = 0;
    for value in values { sum += value; }
    sum;
}

@uses console
func main() {
    var values = array.alloc(3, 7);
    val full = array.slice(values);
    io.println(total(full));
    values[0] = 5;
    io.println(total(full));
    io.println(values[0]);
}
```

This prints `21`, `19`, and `5`: the explicit full view remains usable while
the owner is updated. The existing three-argument
[`array.slice`](../builtins/slice.md) form remains supported for subranges.

The rules are:

- There is no automatic `owned[T]` to `view[T]` conversion at call arguments.
  Passing an owned array directly to a `view[T]` parameter is rejected with a
  diagnostic that suggests `array.slice(...)`. This applies to concrete
  `view[T]` parameters, generic `view[T]` parameters, and explicit type
  arguments such as an explicit `read[view[int]]` call. Owned parameters still move
  their argument, existing `view[T]` arguments pass normally, and a bare
  generic parameter inferred as `owned[U]` still consumes the handle.
- The full-view form accepts owned arrays and views, not fixed-size arrays or
  buffers. Buffers keep their explicit handle APIs and are not converted to
  `view[buffer]`. Use the three-argument form for a subrange of an owned array
  or view.
- Arguments still evaluate once in source order, including named arguments.
  An explicit `array.slice` in a call argument borrows that owned source for
  the rest of the same call's argument evaluation. Multiple read-only slices or
  view arguments of the same owner are allowed. If a later argument moves or
  mutates that owner, the call is rejected with
  `cannot move an owned handle while it is borrowed` or
  `cannot mutate an owned array while it is borrowed`. A mutation evaluated
  before a later slice is allowed, and that view observes the updated state.
  The same source-order conflict rule applies while evaluating the slice's
  own start and end arguments.
- A slice borrow ends after its enclosing call. The owner remains usable for
  later statements, and the resulting view follows the existing lifetime and
  provenance rules: it preserves the caller's arena identity, cannot escape
  the backing arena, and cannot be returned by a function without an explicit
  `in arena_parameter` contract. An input view parameter cannot satisfy that
  contract by itself. Moving the owner after the call does not invalidate an
  existing view, and the owner's arena still governs storage.
- A conditional or `match` expression that selects an existing owner evaluates
  its branch as an owned value and moves that branch's binding. Bind the chosen
  owner first when it must remain usable after the call.

See [full-view slice example](../../examples/memory/full_view_slices.hlo)
and [view and slice reference checks](../builtins/slice.md#example).

## Example

The interval `[1, 3)` covers indices 1 and 2. Index 0 of the view refers to index 1 of the owner. Updating that slot through the owner makes this print `9`.

```helio
import array;
import io;

@uses console
func main() {
    var values = array.alloc(3, 0);
    val tail: view[int] = array.slice(values, 1, 3);
    values[1] = 9;
    io.println(tail[0]);
}
```

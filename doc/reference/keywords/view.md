# `view[T]`

The type of a copyable, read-only view of arena-backed elements. It has `.len`
and checked read indexing. Construct it with `slice`, or let a call borrow a
full view from an `owned[T]` array argument; it does not keep its
arena alive and cannot be written through. See [views](../concepts/views.md)
and [automatic full-view borrows](../concepts/views.md#automatic-full-view-borrows).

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

[Complete example](../../examples/memory/read_only_views_and_subslices.hlo)

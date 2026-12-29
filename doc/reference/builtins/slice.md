# `array.slice`

`array.slice(buffer: owned[T] | view[T], start: int, end: int) -> view[T]`

Returns a read-only, non-copying view over `[start, end)`. Bounds must satisfy
`0 <= start <= end <= buffer.len` or the program traps. Slicing does not move
an owner; the view remains limited by the backing arena lifetime.

Use `slice` for a subrange or a saved view binding. Passing an owned array
directly to a `view[T]` parameter borrows a full-length view automatically
without calling `slice`; see
[automatic full-view borrows](../concepts/views.md#automatic-full-view-borrows).
See [growable arrays](array-push.md) for resizing and slice validity.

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

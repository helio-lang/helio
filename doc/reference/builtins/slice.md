# `array.slice`

```text
array.slice(source: owned[T] | view[T]) -> view[T]
array.slice(source: owned[T] | view[T], start: int, end: int) -> view[T]
```

With one argument, `array.slice(source)` returns a read-only, non-copying view
over the full current contents of `source`. It is equivalent in result to
`array.slice(source, 0, source.len)`, but evaluates `source` exactly once. The
source may be an `owned[T]` array or an existing `view[T]`; the owner is not
moved and remains usable afterward. The one-argument form rejects fixed-size
arrays and buffer handles.

With three arguments, `array.slice(source, start, end)` returns a read-only,
non-copying view over `[start, end)`. Bounds must satisfy
`0 <= start <= end <= source.len` or the program traps. Slicing does not move
an owner; the view remains limited by the backing arena lifetime.

There is no automatic `owned[T]` to `view[T]` conversion at call arguments.
Passing an owned array directly where a `view[T]` parameter is expected is a
compile-time error with a diagnostic suggesting `array.slice(...)`, including
for generic `view[T]` and explicit type-argument calls. Use
`array.slice(owner)` for a full view or the three-argument form for a subrange.
See [full-view slices](../concepts/views.md#full-view-slices) and
[growable arrays](array-push.md) for resizing and slice validity.

## Example

The full view reports length `3`. The interval `[1, 3)` covers indices 1 and 2, and index 0 of the tail refers to index 1 of the owner. Updating that slot through the owner makes the tail print `9`.

```helio
import array;
import io;

@uses console
func main() {
    var values = array.alloc(3, 0);
    val full = array.slice(values);
    val tail: view[int] = array.slice(values, 1, 3);
    values[1] = 9;
    io.println(full.len);
    io.println(tail[0]);
}
```

[Complete example](../../examples/memory/full_view_slices.hlo)

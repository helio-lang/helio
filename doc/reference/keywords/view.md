# `view[T]`

The type of a copyable, read-only view of arena-backed elements. It has `.len`
and checked read indexing. Construct it explicitly with `array.slice(source)`
for a full view or `array.slice(source, start, end)` for a subrange; it does
not keep its arena alive and cannot be written through. Owned array arguments
are not converted automatically to view parameters. See
[views](../concepts/views.md) and
[full-view slices](../concepts/views.md#full-view-slices).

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

[Complete example](../../examples/memory/read_only_views_and_subslices.hlo)

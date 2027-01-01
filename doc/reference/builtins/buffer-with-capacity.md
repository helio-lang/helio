# `buffer.with_capacity`

`buffer.with_capacity(capacity: int) -> owned[buffer]`

`buffer.with_capacity(arena: arena, capacity: int) -> owned[buffer]`

Creates an empty byte buffer with space reserved for `capacity` bytes.
The initial length is zero. The buffer can grow beyond its initial capacity,
including when the requested capacity is zero. Negative capacity, excessive
size or allocation failure traps.

Both forms take positional arguments. Omit the arena for
[automatic storage](../types/scoped-handles.md#automatic-local-storage)
or pass a lexical arena name or arena parameter first.
See [local collections](../../examples/memory/local-collections.hlo).

## Example

Reserve eight bytes, then store two. This prints `2` for the bytes in use and `8` for the space allocated.

```helio
import buffer;
import io;

@uses console
func main() {
    val b = buffer.with_capacity(8);
    buffer.append(b, "Hi");
    io.println(buffer.len(b));
    io.println(buffer.capacity(b));
}
```

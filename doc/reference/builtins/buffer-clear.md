# `buffer.clear`

`buffer.clear(buffer: owned[buffer]) -> void`

`value.clear` and `value.clear()` are equivalent receiver calls on an
`owned[buffer]` handle and do not require `import buffer;`; see
[receiver calls](../concepts/functions-and-calls.md#receiver-calls).

Sets the logical length to zero while retaining allocated capacity for reuse.
It borrows the handle and does not erase or free backing storage.

## Example

Take a snapshot before reusing the storage. This prints `old` followed by `new` because clearing the buffer leaves the saved string intact.

```helio
import buffer;
import io;

@uses console
func main() {
    val b = buffer.new();
    buffer.append(b, "old");
    val saved = buffer.string(b);
    buffer.clear(b);
    buffer.append(b, "new");
    io.println(saved);
    io.println(buffer.string(b));
}
```

[Complete example](../../examples/memory/reusable_buffers.hlo)

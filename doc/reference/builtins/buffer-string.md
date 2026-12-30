# `buffer.buffer_string`

`buffer.buffer_string(buffer: owned[buffer]) -> string`

`value.string` and `value.string()` are equivalent receiver calls on an
`owned[buffer]` handle and do not require `import buffer;`; see
[receiver calls](../concepts/functions-and-calls.md#receiver-calls).

Copies the current buffer bytes into an immutable runtime-owned string. The
copy remains valid after later buffer mutations and after the buffer's arena
exits. The operation borrows the handle.

The returned bytes follow the [automatic text storage rules](../concepts/string-interpolation.md#automatic-text-storage).

## Example

Take a snapshot before reusing the storage. This prints `old` followed by `new` because clearing the buffer leaves the saved string intact.

```helio
import buffer;
import io;

func main() {
    val b = buffer.buffer_new();
    buffer.buffer_append(b, "old");
    val saved = buffer.buffer_string(b);
    buffer.buffer_clear(b);
    buffer.buffer_append(b, "new");
    io.println(saved);
    io.println(buffer.buffer_string(b));
}
```

[Complete example](../../examples/memory/reusable_buffers.hlo)

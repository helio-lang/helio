# `buffer_len`

`buffer_len(buffer: owned[buffer]) -> int`

Returns the current number of bytes. It borrows the move-only handle and does
not transfer it.

## Example

Check the length before removing a byte. This prints `66` for `B`, then `1` for the remaining byte count.

```helio
import io;

func main() {
    val b = buffer_new();
    buffer_append(b, "AB");
    if buffer_len(b) > 0 {
        io.println(buffer_pop(b));
    }
    io.println(buffer_len(b));
}
```

[Complete example](../../examples/memory/reusable_buffers.hlo)

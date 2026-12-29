# `buffer.buffer_pop`

`buffer.buffer_pop(buffer: owned[buffer]) -> int`

Removes and returns the final byte as an `int` in `0..255`. It borrows the
handle. Popping an empty buffer traps.

## Example

Check the length before removing a byte. This prints `66` for `B`, then `1` for the remaining byte count.

```helio
import buffer;
import io;

func main() {
    val b = buffer.buffer_new();
    buffer.buffer_append(b, "AB");
    if buffer.buffer_len(b) > 0 {
        io.println(buffer.buffer_pop(b));
    }
    io.println(buffer.buffer_len(b));
}
```

[Complete example](../../examples/memory/reusable_buffers.hlo)

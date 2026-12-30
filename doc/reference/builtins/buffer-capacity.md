# `buffer.buffer_capacity`

`buffer.buffer_capacity(buffer: owned[buffer]) -> int`

`value.capacity` and `value.capacity()` are equivalent receiver calls on an
`owned[buffer]` handle and do not require `import buffer;`; see
[receiver calls](../concepts/functions-and-calls.md#receiver-calls).

Returns currently allocated byte capacity. It borrows the handle and does not
transfer it. Capacity can grow after pushes or appends.

## Example

Reserve eight bytes, then store two. This prints `2` for the bytes in use and `8` for the space allocated.

```helio
import buffer;
import io;

func main() {
    val b = buffer.buffer_with_capacity(8);
    buffer.buffer_append(b, "Hi");
    io.println(buffer.buffer_len(b));
    io.println(buffer.buffer_capacity(b));
}
```

[Complete example](../../examples/memory/local-collections.hlo)

# `buffer.append`

`buffer.append(buffer: owned[buffer], text: string) -> void`

Appends every byte of `text`, including NUL bytes. It borrows the handle and
may grow storage in the same arena.

## Example

Push a single byte (`72` encodes `H`), then append a whole string. The same buffer now holds `Hello`, which the last line prints.

```helio
import buffer;
import io;

@uses console
func main() {
    val word = buffer.new();
    buffer.push(word, 72);
    buffer.append(word, "ello");
    io.println(buffer.string(word));
}
```

[Complete example](../../examples/memory/reusable_buffers.hlo)

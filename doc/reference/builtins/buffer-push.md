# `buffer.push`

`buffer.push(buffer: owned[buffer], byte: int) -> void`

Appends one byte. `byte` must be in `0..255`: an invalid integer literal is a
compile error, while an invalid dynamic value traps. The operation borrows the
handle and may grow arena-backed storage.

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

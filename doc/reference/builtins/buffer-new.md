# `buffer.new`

`buffer.new() -> owned[buffer]`

`buffer.new(arena: arena) -> owned[buffer]`

Creates an empty growable byte buffer with zero initial capacity.
Call `buffer.new()` for [automatic storage](../types/scoped-handles.md#automatic-local-storage)
or pass a lexical arena name or arena parameter to choose the storage.
Growth uses the same arena.

Buffer operations borrow the handle. Assigning it or passing it to an
ordinary function moves it. See [local collections](../../examples/memory/local-collections.hlo).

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

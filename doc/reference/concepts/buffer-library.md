# Buffer library

`import buffer;` exposes `buffer.buffer_new`, `buffer.buffer_with_capacity`,
`buffer.buffer_len`, `buffer.buffer_capacity`, `buffer.buffer_clear`,
`buffer.buffer_pop`, `buffer.buffer_push`, `buffer.buffer_append`, and
`buffer.buffer_string`. There are no global aliases. The opaque element type
`buffer` in `owned[buffer]` remains available without an import.

```helio
import buffer;
import io;
func main() {
    val message = buffer.buffer_new();
    buffer.buffer_append(message, "Hello");
    buffer.buffer_push(message, 33);
    io.println(buffer.buffer_string(message));
}
```

This prints `Hello!`. Constructors accept automatic storage or an explicit
arena. Native declarations retain the explicit arena signature; the compiler
also checks the automatic form and result provenance. Reads borrow the handle,
mutations preserve its ownership, and conversion to string copies its bytes.
The borrowed operations also accept parenthesis-free zero-argument receiver
calls: `buffer.len`/`.len()`, `buffer.capacity`/`.capacity()`,
`buffer.string`/`.string()`, `buffer.clear`/`.clear()`, and
`buffer.pop`/`.pop()`. These calls do not require `import buffer;` and leave the
qualified functions unchanged; see
[receiver calls](functions-and-calls.md#receiver-calls).
See the [buffer contracts](../builtins/README.md#arena-storage)
and [buffer lesson](../../cookbook/05-c-buffers.md).

[Complete example](../../examples/memory/qualified-libraries.hlo).

# Buffer library

`import buffer;` exposes `buffer.new`, `buffer.with_capacity`,
`buffer.len`, `buffer.capacity`, `buffer.clear`,
`buffer.pop`, `buffer.push`, `buffer.append`, and
`buffer.string`. There are no global aliases. The opaque element type
`buffer` in `owned[buffer]` remains available without an import.

```helio
import buffer;
import io;
@uses console
func main() {
    val message = buffer.new();
    buffer.append(message, "Hello");
    buffer.push(message, 33);
    io.println(buffer.string(message));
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

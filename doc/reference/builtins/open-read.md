# `io.open_read`

Use `import io;` and the qualified call. Unqualified calls are rejected.
See the [I/O library](../concepts/io-library.md) and [scoped streams](../keywords/stream.md).

`io.open_read(path: string) -> io.Stream`

Opens an existing binary file for scoped or explicit reading and returns a
move-only [`io.Stream`](../types/io-stream.md). The path is validated and path
or open failures trap; use the [`stream`](../keywords/stream.md) scope when
open failures must be recoverable. The returned handle must be closed with
[`io.stream_close`](stream-close.md) or automatically by a scoped stream.

## Example

```helio
import io;

@uses console, filesystem
func main() {
    val input = io.open_read("/dev/null");
    match io.stream_close(input) {
        ok(closed) { io.println(closed); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
}
```

Requires the `filesystem` effect in the calling function; declare it with [`@uses`](../keywords/uses.md). See [function effect contracts](../concepts/effect-contracts.md).

[Complete example](../../examples/io/scoped_streams.hlo)

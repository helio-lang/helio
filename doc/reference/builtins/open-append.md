# `io.open_append`

Use `import io;` and the qualified call. Unqualified calls are rejected.
See the [I/O library](../concepts/io-library.md) and [scoped streams](../keywords/stream.md).

`io.open_append(path: string) -> io.Stream`

Opens or creates a binary file for appending and returns a move-only
[`io.Stream`](../types/io-stream.md). The path is validated and path or open
failures trap; use the [`stream`](../keywords/stream.md) scope when open
failures must be recoverable. Close the handle with
[`io.stream_close`](stream-close.md) or automatically by a scoped stream.

## Example

```helio
import io;

@uses console, filesystem
func main() {
    val output = io.open_append("/dev/null");
    match io.stream_write(output, "discard") {
        ok(count) { io.println(count); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
    io.stream_close(output);
}
```

Requires the `filesystem` effect in the calling function; declare it with [`@uses`](../keywords/uses.md). See [function effect contracts](../concepts/effect-contracts.md).

[Complete example](../../examples/io/scoped_streams.hlo)

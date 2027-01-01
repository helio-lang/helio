# `io.Stream`

`io.Stream` is the opaque move-only typed file stream handle from `import io;`.
It carries no public fields, cannot be constructed directly, and never exposes
an integer stream identifier.

`io.Stream` is returned by [`io.open_read`](../builtins/open-read.md),
[`io.open_write`](../builtins/open-write.md), and
[`io.open_append`](../builtins/open-append.md), or bound automatically inside a
[`stream`](../keywords/stream.md) scope. Read-only operations
[`io.stream_read_line`](../builtins/stream-read-line.md) and
[`io.stream_write`](../builtins/stream-write.md) borrow the handle without
moving it. [`io.stream_close`](../builtins/stream-close.md) consumes it; use
after close or double close is a compile-time use-after-move error.

A `io.Stream` is move-only. It cannot be copied, stored in a fixed array,
struct field, `option`, or `result`, and a scoped stream binding additionally
cannot be moved, returned, or closed manually. Explicit handles created by
`io.open_*` may be moved to another binding or passed to a function that takes
`io.Stream`; the source is marked moved. Explicit handles are not arena-owned:
destroying an arena releases memory only and never closes a stream. Explicit
callers are responsible for calling `io.stream_close`; unclosed handles are
closed by the process-exit runtime cleanup only.

## Example

```helio
import io;

@uses console, filesystem
func main() {
    val input = io.open_read("/dev/null");
    match io.stream_read_line(input) {
        ok(line) {
            match line {
                some(text) { io.println("unexpected"); }
                none { io.println("empty"); }
            }
        }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
    match io.stream_close(input) {
        ok(closed) { io.println("closed $closed"); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
}
```

See [scoped streams](../keywords/stream.md) and the
[I/O library](../concepts/io-library.md).

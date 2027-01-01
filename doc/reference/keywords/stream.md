# `stream`

Opens a typed stream handle for a lexical scope and guarantees one cleanup
attempt when the scope finishes or exits early.

```text
stream read Expr as name Block
stream write Expr as name Block
stream append Expr as name Block
```

`Expr` must be a `string` and is evaluated once. The modes are read, write, and
append. `name` is an immutable binding of the opaque move-only type
[`io.Stream`](../types/io-stream.md) inside `Block`; it cannot be copied,
moved, returned, stored in aggregates, or closed manually. Use
[`io.stream_read_line`](../builtins/stream-read-line.md) and
[`io.stream_write`](../builtins/stream-write.md) inside the block.

The scope is an expression of type `result[bool, io.IoError]`:

- A path or open failure yields `err(io.IoError)` with operation `"path"` or
  `"open"`, and the body does not run. No close is attempted because no stream
  was opened.
- Normal body completion closes the stream once. Success yields `ok(true)`;
  a close failure yields `err(io.IoError)` with operation `"close"`.
- A close failure is never discarded when the body succeeds or fails. If the
  body exits with `return` or `?`, the enclosing function must return
  `result[..., io.IoError]`. Every active scoped stream is closed once in
  reverse order. A close failure replaces the returned result with its close
  error; if the body was already returning an error, `operation`, `kind`, and
  `code` keep the close error and `message` appends
  `; body: operation/kind: message`. With nested close failures, the first
  close failure's operation, kind, and code are kept and later failures are
  appended to `message`.
- `break` and `continue` cannot leave an active stream scope. Loops inside the
  block may use them normally. Leaving a loop does not close the stream; the
  scope closes once when the block itself finishes.
- Opening and closing the stream are implicit filesystem operations, so the
enclosing function must declare `filesystem` with
[`@uses`](uses.md) (and cover `console` separately for any printing).
The scope result must be bound, matched, returned, or propagated with `?`.
  Discarding it as an expression statement, block tail, wildcard binding, or
  branch result is a compile-time error before C generation, even when the body
  always returns early, because a failed open skips the body and still yields
  an error result.
- Stream close order is independent of arena cleanup. Arenas release memory
  and never close files. Moved arena owners and automatic collections inside
  the block follow their normal ownership and teardown rules.

This form never exposes an integer stream identifier. The older trapping
[`io.file_open_read`](../builtins/file-open-read.md) family remains available
for compatibility and explicit control with integer identifiers.

## Example

This prints `0` for an empty file.

```helio
import io;

@uses filesystem
func lines(path: string) -> result[int, io.IoError] {
    var count = 0;
    stream read path as input {
        for true {
            match io.stream_read_line(input)? {
                some(line) { count += 1; }
                none { break; }
            }
        }
    }?;
    ok(count);
}

@uses console, filesystem
func main() {
    match lines("/dev/null") {
        ok(count) { io.println(count); }
        err(error) { io.println("${error.operation}/${error.kind}"); }
    }
}
```

See [I/O library](../concepts/io-library.md), [scoped stream example](../../examples/io/scoped_streams.hlo),
and [ADR 0037](../../internals/decisions/0037-recoverable-scoped-streams.md).

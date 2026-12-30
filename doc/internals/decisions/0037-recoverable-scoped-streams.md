# ADR 0037: Recoverable scoped streams and guaranteed cleanup

**Status:** Accepted

## Context

H3b in the [human ergonomics plan](../human-ergonomics-plan.md) asked for a
typed streaming handle and a scoped use form that guarantees exactly one
cleanup attempt on normal completion, early `return`, `?` propagation, and loop
exits. The legacy `io.file_*` API exposed integer identifiers, trapped on every
failure, and left closing to the programmer. H3a established recoverable
whole-file results and the public `io.IoError` value type.

The design gate required concrete valid and invalid programs, close-error
precedence, represented failures for open/read/write/close, no raw identifiers
in the new contract, and a decision about early exits, arena cleanup, moved
owners, and tagged payloads. Tagged payloads already excluded `arena_owner`
and owner structs. Returning a move-only stream inside `result` would require a
new ownership representation and teardown rule, so this slice avoids that
representation rather than weakening existing tagged-value rules.

## Decision

Add an opaque, fieldless, move-only type `io.Stream`. It lowers to a runtime
stream pointer, not an integer identifier. Values cannot be constructed,
copied, stored in arrays, structs, or tagged results, or printed. Explicit
operations are:

```helio
io.open_read(path: string) -> io.Stream
io.open_write(path: string) -> io.Stream
io.open_append(path: string) -> io.Stream
io.stream_read_line(handle: io.Stream) -> result[option[string], io.IoError]
io.stream_write(handle: io.Stream, text: string) -> result[int, io.IoError]
io.stream_close(handle: io.Stream) -> result[bool, io.IoError]
```

The `open_*` helpers trap on path or open failure for explicit advanced use.
`stream_read_line` and `stream_write` borrow the move-only handle and report
read/write failures in typed results. `stream_close` consumes the handle,
attempts one close, marks it closed, and reports close failure as
`err(io.IoError)`. Static move checks reject use after close and double close;
the runtime also keeps closed stream records until process exit so misuse of
an explicit handle traps instead of double-closing freed state.

Add a scoped expression form:

```helio
stream read Expr as name Block
stream write Expr as name Block
stream append Expr as name Block
```

`Expr` is a `string` evaluated once. `name` is an immutable scoped `io.Stream`
binding visible only in `Block`. It cannot be copied, moved, returned, stored,
or closed manually; read/write operations borrow it. The scope expression has
type `result[bool, io.IoError]`:

- Path or open failure yields `err(io.IoError)` and does not run the body.
  No close is attempted because no resource was opened.
- Normal body completion closes once. Success is `ok(true)`; close failure is
  `err(io.IoError)` with operation `"close"`.
- Early `return` or `?` inside a scope is permitted only when the enclosing
  function returns `result[..., io.IoError]`. Every active scope closes once in
  reverse order before the return. A successful close preserves the original
  return or propagation value. A failed close replaces that result with the
  close error. If the body was already returning an `err(io.IoError)`, the
  close error keeps its operation and kind and appends
  `; body: operation/kind: message` to `message`. Nested close failures keep
  the first close failure and append later failures.
- `break` and `continue` cannot leave an active stream scope. Loops inside the
  block use them normally. Leaving the block always closes once.
- The scope is a normal expression; its result must be bound, matched,
  returned, or propagated with `?` by the caller. Discarding it as an
  expression statement, block tail, branch result, or wildcard binding is
  rejected before `cc`, including when the body always returns early because a
  failed open skips the body and still yields an error result.

Generated C keeps a stream scope entry on the cleanup stack with arenas.
Normal completion emits the single close on the normal path; early returns
emit close calls for every active stream while the ordinary arena teardown
still runs in LIFO order. Arenas release memory only and never close files, so
stream cleanup is independent of lexical arena cleanup, moved arena owners,
and automatic collections. A scoped handle cannot escape or be moved, so
teardown always refers to the original binding.

The legacy `io.file_*` integer operations remain trapping compatibility APIs.
New code uses the typed scoped API, which does not expose integer identifiers.
`io.IoError` keeps its existing fields and kind vocabulary; streaming
operations use `"path"`, `"open"`, `"read"`, `"write"`, and `"close"`.

## Gate evidence

Valid programs include a line-count loop with `stream read ... as input` and
`?`, nested read/write scopes, early `return ok(...)` inside a scope, `?` on a
read/write result, loop `break`/`continue` inside the block, explicit typed
open/read/write/append/close, and a close-failure path on `/dev/full` where a
successful or failed body returns the close error.

Invalid programs rejected before `cc` include scoped manual close, copying or
moving a scoped handle, returning a scoped handle, early exit from a function
not returning `result[..., io.IoError]`, `break`/`continue` crossing the scope,
discarded scope results (bare statements, tails, branches, and wildcard
bindings, including early-return bodies), explicit double close, use after
explicit close, explicit aliasing moves, `option[io.Stream]`/`result[io.Stream,
...]`, stream struct fields, stream array elements, wrong direction-independent
argument types, invalid modes, and missing `as`.

## Consequences

Focused regressions in `tests/streams.sh` cover all exits, failed open/read/
write/close, close precedence, rejected discarded scope results, legacy double
close/use after close, diagnostics, and Stage 0–2 parity through the normal
bootstrap suite. The canonical contract
is in [`stream`](../../reference/keywords/stream.md) and
[`io.Stream`](../../reference/types/io-stream.md). Moving a stream inside a
tagged payload remains unsupported and can be designed separately if needed.

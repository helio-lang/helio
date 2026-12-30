# ADR 0035: Recoverable whole-file I/O with typed errors

**Status:** Accepted

## Context

The H3a design gate in the
[human ergonomics plan](../human-ergonomics-plan.md) asked for additive,
qualified whole-file operations that return `result` values and a typed I/O
error. Existing `io.read_file` and `io.write_file` calls trap on ordinary
failures and remain available for programs that want that behavior. A
successful design must define which failures are recoverable, preserve
automatic text storage, and work across Stages 0–2 without new language
syntax.

## Decision

Add two bundled `io` native functions and one public module struct:

```helio
pub struct IoError {
    operation: string;
    kind: string;
    message: string;
}

pub native func read_file_result(path: string) -> result[string, IoError];
pub native func write_file_result(path: string, text: string) -> result[int, IoError];
```

The read success payload is the byte string; the write success payload is the
number of bytes written. `io.IoError` exposes the failing stage (`operation`),
a stable category (`kind`), and a human-readable `message`. Recognized OS
errors map to `invalid_path`, `not_found`, `permission_denied`,
`is_directory`, `read_only`, and `no_space`; other failures use `io`, and a
positive short write uses `partial_write`. Path validation, open, seek, size,
read, write, flush, close, and partial-write failures are recoverable.
Allocation failure and runtime invariant violations remain traps.

The runtime returns a private `HIoResult` record; C99 lowering converts it to
the concrete tagged `result` and `IoError` struct layout. The operation,
kind, and message fields and successful bytes use the destination text arena
selected by the existing storage planner, or process storage when the value
may be retained. The compiler installs a module-scoped placeholder struct so
`stdlib/io.hlo` can declare and validate the native signatures while the
struct remains a normal public value type usable in annotations, matches,
fields, and `?` propagation.

## Consequences

File readers and writers can report expected failures without trapping while
older trapping calls and streaming handle behavior remain unchanged. The
contract is documented in
[`io.IoError`](../../reference/types/io-error.md) and the two builtin pages.
Scoped streaming handles, guaranteed cleanup, and close-error precedence for
streams remain a separate H3b decision.

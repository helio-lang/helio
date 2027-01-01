# ADR 0059: File metadata and richer file errors

**Status:** Accepted

## Context

S2 added recoverable filesystem queries and directory operations, but callers
still needed several single-purpose queries to inspect an entry and could not
recover its size, permissions, or timestamps. `io.IoError` also exposed only
`operation`, `kind`, and `message`; unmapped host failures collapsed into the
`io` kind, and callers had no numeric host error detail for diagnostics.

## Decision

Add a public value struct and one `filesystem`-effect native query to bundled
`io`:

```helio
pub struct FileMetadata {
    size: int;
    permissions: int;
    is_file: bool;
    is_directory: bool;
    modified_time_ms: int;
    accessed_time_ms: int;
    changed_time_ms: int;
}

pub native func metadata(path: string) -> result[FileMetadata, IoError];
```

`io.metadata` follows symbolic links (`stat` semantics). Missing paths and
unresolved links are errors (`operation: "stat"` with kinds such as
`not_found`, `not_directory`, or `symlink_loop`) rather than `ok(false)`.
Sizes are bytes, permissions are the low POSIX mode bits (`07777`), and
timestamps are milliseconds since the Unix epoch. Other entry types set both
kind flags to `false`. The success struct is copyable and contains no text;
error strings follow the existing automatic result-text storage rules. The
query is a snapshot and does not reserve the path.

Extend `io.IoError` with a trailing `code: int` field. For failures mapped from
a host system call, `code` is that numeric host error (`errno` on POSIX); for
path validation and other non-host failures it is `0`. `kind` remains the
portable decision category. Expand the stable kind mapping with `cross_device`,
`symlink_loop`, `invalid_input`, `busy`, `too_many_open_files`, and
`file_too_large`, while retaining the existing kinds and `io` fallback.
Streaming close errors preserve their own `code`; a close error that takes
precedence over a body error keeps the close `code` and appends the body
summary to `message`.

Runtime lowering uses the private `HMetadataResult` record and
`h_metadata_result[_in]` helpers. `HIoResult`, `HDirResult`, `HMetadataResult`,
and `HStreamStatus` carry the host code through the existing result conversions
and C99 emitters. The compiler installs a placeholder `FileMetadata` type in
the hosted program catalog and Stage 0 seed so bundled `io` native signature
validation can compare the declared result before `stdlib/io.hlo` replaces the
placeholder fields with the parsed public struct. Both emitted metadata success
and failure initializers are keyed by public struct field names, so field order
stays consistent across stages.

## Consequences

Programs can inspect entries and branch on stable failure kinds while keeping
optional host error detail for diagnostics. The added struct keeps value
semantics, no new syntax, and no new effect; all query and error behavior
requires `filesystem`. Permissions remain raw host mode bits and timestamps
remain raw epoch milliseconds; calendar formatting, decoded ownership, and a
public time/duration API remain for S4 and later work. Verified with focused
metadata, richer-error, effect, ownership, and diagnostic tests, `make test`,
`make docs-check`, and `make bootstrap-check`.

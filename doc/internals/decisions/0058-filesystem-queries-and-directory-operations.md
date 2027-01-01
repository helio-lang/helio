# ADR 0058: Recoverable filesystem queries and directory operations

**Status:** Accepted

## Context

The v1.0.0 core capability gate requires path and directory operations with
recoverable failures. H3a already established `result[..., io.IoError]` for
whole-file I/O and H3b established typed stream cleanup. Path operations in
`path` are deliberately lexical and pure. The remaining S2 slice needs
filesystem queries, directory creation/removal/rename, and directory listing
without adding new language syntax or violating arena ownership.

## Decision

Add these public functions to bundled `io`, all requiring the `filesystem`
effect:

```helio
pub native func exists(path: string) -> result[bool, IoError];
pub native func is_file(path: string) -> result[bool, IoError];
pub native func is_directory(path: string) -> result[bool, IoError];
pub native func read_dir(path: string, memory: arena) -> result[owned[string], IoError];
pub native func create_dir(path: string) -> result[bool, IoError];
pub native func create_dir_all(path: string) -> result[bool, IoError];
pub native func remove_file(path: string) -> result[bool, IoError];
pub native func remove_dir(path: string) -> result[bool, IoError];
pub native func rename(from: string, to: string) -> result[bool, IoError];
```

Queries treat a missing path (or a non-directory intermediate component) as
`ok(false)` and report unexpected host failures as `err(IoError)`. Mutations
return `ok(true)` on success. Directory listing returns raw entry names sorted
in ascending unsigned byte order, excluding `.` and `..`; the array, copied
names, and error strings use the explicit `memory` arena. Its catalog binding
records that arena as the result lifetime, so ordinary move and escape rules
apply without introducing automatic fresh collection inference for a tagged
native result.

Runtime lowering uses `HIoResult` for existing and new scalar/bool result
operations (with a bool payload field) and `HDirResult` for `read_dir`.
`IoError` gains the stable kinds `not_directory`, `already_exists`, and
`not_empty`. The Stage 0 seed catalog accepts the declarations for bundled
`io` validation, while hosted Stages 1–2 implement the public behavior; both
emitters share the same catalog type ordering and lowering shape.

## Consequences

Programs can inspect and manage directories without trapping on expected host
failures while keeping path helpers pure. Directory listings are deterministic
and remain tied to an explicit arena; returning one from a user function needs
an `in` lifetime clause or direct return within the caller's arena scope.
Metadata queries (sizes, timestamps, permissions), recursive removal, and
finer-grained error detail remain for S3 and later work. Verified with focused
filesystem, ownership, effect, and negative tests, `make test`,
`make docs-check`, and `make bootstrap-check`.

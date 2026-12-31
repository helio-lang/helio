# ADR 0049: Check language-server documents in module mode

**Status:** Accepted

## Context

The language server originally checked every open root document with the same
entry-point rule as `helio build`, suppressing `missing main function` only
when another open document imported that file. Opening a standalone module,
including a compiler module such as `compiler/checker.hlo`, therefore produced
a false `missing main function` diagnostic and stopped before checking the
rest of the file.

## Decision

`helio_check` keeps requiring `main` for CLI and build roots. A new internal
`helio_check_module` boundary shares the same request-local source loading,
overlays, imports, diagnostics, and cleanup, but calls the checker in module
mode. In module mode a missing `main` is allowed; when `main` is present its
parameter and return rules are still validated. All other declarations and
bodies are checked normally.

`helio lsp` uses module mode for every open document. It still skips imported
open modules already covered by an open root and keeps the existing versioning,
clearing, and import behavior. `helio build`, `run`, `emit-c`, and `check`
continue to use entry mode and report `missing main function` when their root
has no `main`.

This supersedes the imported-module-only entry suppression in
[ADR 0039](0039-editor-checking-and-language-server.md).

## Consequences

Modules without `main` are valid editor documents and still receive body and
type diagnostics. Standalone programs that omit `main` are reported by the
build and check commands rather than the editor. Files that rely on an
external build bundle without importing their dependencies, such as the
concatenated `compiler/*.hlo` sources, are checked in isolation and may report
their missing cross-file declarations; module mode removes only the erroneous
entry-point requirement.

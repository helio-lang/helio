# ADR 0039: Editor checking and diagnostics-first language server

**Status:** Accepted

## Context

The compiler already had spans, a check-before-`cc` pipeline, and caret
diagnostics, but `emit-c` loaded only disk files and terminated on the first
frontend error. Editors need to check unsaved buffers, including unsaved
imports, and need structured locations instead of rendered text. The
[compiler foundation](../language-server-compiler-foundation-proposal.md) and
[language server](../language-server-vscode-proposal.md) proposals defined the
boundaries: request-local source overlays, a non-exiting check result, and a
diagnostics-only LSP for the local VS Code extension.

## Decision

`stage0/check.c` owns a request-local `helio_check` operation shared by Stage 0
and hosted stages. It canonicalizes overlay keys and file-relative imports with
realpath first and a local lexical fallback for unsaved files, ignores overlays
for bundled `stdlib/` paths, and returns either a structured source diagnostic
(path, byte start/end, severity, message, rendered text and source snapshots),
a host failure, or success without generating C or invoking `cc`. Overlay
checks copy source snapshots before releasing request allocations.

While a check request runs, `error()` and the runtime `h_fail()` hook unwind
with `longjmp` to a request trap instead of exiting. The trap resets the hosted
parser/checker bridge state and frees runtime allocations and arenas created by
the request, preserving earlier compiler state. The disk-backed CLI is `helio
check <file.hlo>`: exit `0` on success, `1` for source errors with the existing
caret rendering, and `2` for host failures. Existing `build`, `run`, and
`emit-c` paths keep their prior error behavior and output.

The language server is the `helio lsp` subcommand of the existing compiler
executable. `stage0/lsp.c` implements bounded stdio framing with an explicit
small header limit, a private JSON parser that rejects non-finite or
unrepresentable numeric request IDs with valid JSON-RPC errors, document
overlays, full-document sync, a 60 ms debounce, versioned
`publishDiagnostics`, UTF-16 position conversion with negotiated UTF-8, and
stale diagnostic clearing. It rechecks open documents conservatively,
suppresses entry-point diagnostics for open modules imported by another open
root (now generalized by [ADR 0049](0049-lsp-module-mode.md)), and caches last
non-empty payloads per URI. The local VS Code extension
is authored in TypeScript at `editors/vscode-helio/src/extension.ts` and
compiled reproducibly to generated `editors/vscode-helio/extension.js` with a
pinned TypeScript dev dependency; the client has no runtime extension
dependencies and only spawns the server, forwards buffers, and renders
diagnostics. It does not parse Helio or derive semantic diagnostics.

## Consequences

The same compiler checker is the authority for CLI and editor diagnostics, and
the server has no external runtime dependencies or temporary project file
generation. Stage 0 gained relative string-import parsing and the module walk
visits root-owned imports so local-module and cycle checks behave consistently.
Only the first frontend error is reported per request; multiple-error recovery,
incremental parsing, symbol queries, completion, hover, navigation, formatting,
and code actions remain deferred. Packaging the extension or server for
platform distribution is also deferred.

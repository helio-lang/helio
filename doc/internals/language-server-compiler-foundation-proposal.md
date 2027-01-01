# Editor-facing compiler foundation

**Status:** Implemented. In hosted Stages 1 and 2 the contract below is
realized by `compiler/compile.hlo` over narrow runtime host bindings and
exposed through `helio check` and the language server; the Stage 0
bootstrap-only seed retains no check/LSP or overlay policy. See the
[implementation notes](#implementation-notes) for the implemented details.

## Motivation

The compiler already retains source spans, checks before invoking `cc`, and
supports `emit-c` without a native build. `emit-c` still reads a root file and
its imports from disk, generates C on success, and terminates the process on
the first frontend error. An editor needs to check the text a user is editing,
including unsaved imports, and receive a diagnostic it can locate without
parsing a rendered caret message. The [language-server proposal](language-server-vscode-proposal.md)
depends on this foundation.

This is compiler infrastructure, not a change to Helio language semantics.
`doc/reference/` remains authoritative for user-visible behavior. The existing
compiler's diagnostic text and Stage 0–2 parity remain compatibility gates.

## Proposed contract

Expose a compiler check operation that takes a root `.hlo` path and a map of
open-file source overlays, keyed by resolved local paths. An overlay replaces
disk contents for that source during one check. The root may itself be an
overlay. File-relative imports resolve relative to their owning source path,
then load the overlay for the resolved path when present; bundled standard
libraries continue to come from the compiler's checkout. Preserve the
existing duplicate, ambiguous, missing, and cyclic import checks.

Return a check result rather than exiting:

- Success or failure, with no C generation or native compiler invocation.
- For each diagnostic: source path, start and end **byte offsets** in that
  source, severity, message, and an optional stable code. The initial result
  may contain only the first frontend error because current checking stops
  there. Do not claim multiple errors until recovery is implemented and tested.
- A distinct host or protocol failure for unreadable files, invalid overlays,
  and internal failures. A source error must not terminate a persistent
  language-server process.

The compiler owns byte offsets; the language server converts them to the
client's negotiated position encoding. Existing command-line caret rendering
must continue to use the same underlying span and message. A proposed
`helio check <file.hlo>` command would expose a quick disk-backed check for
humans and automation, with zero exit status on success and nonzero on errors.
Its exact spelling and output belong in the CLI reference when implemented.

## Boundaries and sequence

1. Define a request-local source provider for the root, imports, and overlays.
   Keep path normalization and source identity consistent with today's module
   resolver, including symlinks. Reject unsupported non-file URIs at the
   language-server boundary. Do not write editor buffers to temporary project
   files.
2. Separate parse and semantic checking from C emission. Give the hosted
   driver and Stage 0 seed equivalent check behavior. Reuse the existing
   frontend; avoid a second parser or checker for the editor.
3. Route frontend errors through a request-local result instead of the current
   process-wide failure path. Preserve existing formatted CLI diagnostics.
   Ensure allocation and error unwinding leave a persistent server ready for
   the next request, including after malformed source or imports.
4. Add the disk-backed CLI command, then the in-memory overlay API needed by
   LSP. This sequencing gives a testable check boundary before protocol work.

Do not expose C-owned AST pointers or hosted bridge handles as a public API.
The initial contract supplies diagnostics only; later symbol and type queries
need a separate design with explicit lifetimes and source-version identity.

## Verification gates

- Existing `build`, `run`, `emit-c`, error text, and native output remain
  unchanged for the same disk files.
- The check operation accepts valid single-file and imported programs without
  emitting C or starting `cc`; invalid code returns a diagnostic at the same
  source span as the CLI compiler.
- Unsaved changes to a root or imported file affect the result; replacing an
  overlay or checking a second request does not reuse stale source or state.
- Errors in imports identify the imported file. Missing or cyclic imports,
  invalid source, and repeated failed requests do not terminate the check
  service.
- Verify non-ASCII text before a diagnostic, tabs, CRLF, and EOF spans so byte
  offsets remain unambiguous. Position conversion is tested in the server.
- Run focused checks, `make test`, `make docs-check`, and
  `make bootstrap-check`. Compare Stage 0, Stage 1, and Stage 2 checking
  behavior and diagnostics before calling the foundation complete.

## Deferred work

Multiple-error recovery, persistent AST caches, incremental parsing,
workspace-wide indexing, and language symbol queries are separate milestones.
The first implementation can recheck a complete affected root after a short
editor debounce if responsiveness is measured and acceptable.

## Implementation notes

In hosted Stages 1 and 2, `compiler/compile.hlo` implements the request-local
provider and structured result boundary; the Stage 0 bootstrap-only seed does
not compile check or overlay services. Overlays are canonicalized with the same
realpath-first/local-lexical normalization used for imports, bundled `stdlib/`
paths ignore overlays, and source snapshots accompany the diagnostic result so
the server converts byte offsets with the exact checked bytes. Frontend
`error()` and host `h_fail()` paths longjmp through the narrow runtime guard in
`runtime/helio_host.h` to a per-request trap when checking; parser/checker
state lives in the Helio model graph, and additions to the runtime allocation
and arena lists are released after each request. Existing `build`, `run`,
`emit-c`, and their diagnostics keep the old rendered path.

The CLI contract is `helio check <file.hlo>`: success exits `0` silently,
source errors exit `1` with the shared caret diagnostic on stderr, and host
failures exit `2`. Source diagnostics retain the first frontend error only;
the structured result has path, byte start/end, severity, message, and rendered
text. The module walk now also visits root-owned imports for cycle detection,
so missing and cyclic imports produce normal source diagnostics rather than
terminating a request. Stage 0 gained the same relative-string import parsing
so its check path can exercise the same local-module cases.

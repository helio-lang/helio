# Language server and VS Code integration

**Status:** Implemented for the diagnostics-only first slice described below.
See the [implementation notes](#implementation-notes) for the adjustments made
while shipping the server and local extension.

## Goal and dependency

Provide diagnostics from the real Helio checker while a user edits `.hlo`
files. Use a reusable Language Server Protocol (LSP) process and extend the
existing `editors/vscode-helio` syntax extension with a small client. The
[compiler foundation](language-server-compiler-foundation-proposal.md) must
first provide in-memory source overlays, structured diagnostics, and checking
that does not emit C or terminate on a user error.

The first release offers diagnostics only. Syntax highlighting, comments,
brackets, and icons continue to come from the existing extension. Completion,
hover, definition, references, rename, formatting, and code actions require
separate query and product designs; syntax guesses must not stand in for
compiler knowledge.

## Proposed architecture

```text
VS Code extension (TypeScript client)
    <-> LSP over stdio
Helio language-server process (Helio/C host support)
    -> editor-facing compiler check operation
    -> root file, open-file overlays, imports, bundled libraries
```

The server should be an editor-independent executable using the compiler's
hosted frontend and C support where Helio cannot yet express the necessary
host services. It must not launch `cc`. A compact protocol parser in host
support is acceptable under the zero-external-dependency rule; pending public
JSON-library work (S5) must not block a private LSP transport parser. Keep
protocol parsing bounded and separate from language parsing. Protocol output
uses stdout exclusively; logs and crashes go to stderr.

VS Code's extension host needs a client entry point. TypeScript and its
generated JavaScript are permitted **only** in VS Code language-server
integration and future IDE-related tooling, per the limited exception in
`AGENTS.md`. No TypeScript is proposed for the compiler, runtime, standard
library, language examples, or the server's analysis logic. The client may
use the VS Code language-client package; the server retains the project's
zero-external-dependency target.

## First protocol slice

- Use LSP stdio framing and JSON-RPC. Handle `initialize`, `initialized`,
  `shutdown`, and `exit` correctly; advertise only capabilities that work.
- Accept `textDocument/didOpen`, `didChange`, `didSave`, and `didClose` for
  local `.hlo` files. Start with full-document synchronization and versioned
  buffers. Incremental edits are an optimization after full sync is correct.
- Publish diagnostics for the current document and any open imported files
  affected by a check. Clear previously published diagnostics when a file is
  fixed or closed, or when an import disappears. A diagnostic from an unopened
  import may be published under that file's URI when available.
- Recheck after a short debounce and discard results for superseded document
  versions. A root's dependency graph determines which open roots to recheck
  when an imported file changes; a conservative recheck is acceptable first.
- Use the negotiated LSP position encoding, defaulting to UTF-16 when none is
  negotiated. Convert compiler byte offsets to zero-based line and character
  positions using the exact source snapshot checked. Cover multibyte text,
  surrogate pairs, CRLF, tabs, and EOF. Never treat byte columns as LSP
  character offsets.
- Support one or more workspace folders without mixing source overlays or
  diagnostics across folders. Resolve the server executable from the local
  checkout or an explicit extension setting, and report startup failures in
  the editor. Packaging and platform targets are separate release decisions.

The VS Code client should only launch the server, forward document state, and
surface status/errors. It should not parse `.hlo` or derive its own semantic
diagnostics. Avoid generating project files as a way to check unsaved buffers.

## Verification and release gates

Exercise the server through real framed LSP messages, including fragmented
input, malformed messages, repeated requests, shutdown, and a source error
followed by a corrected document. Check that one edit produces diagnostics
for the newest version only, imported-file errors use the correct URI, and
fixing or closing a file clears stale diagnostics. Validate UTF-16 positions
with non-ASCII text and CRLF. Keep protocol failures from corrupting the next
message or writing non-protocol output to stdout.

Run the compiler's mandatory test and bootstrap gates for any compiler or
bridge changes, plus focused server protocol tests and a VS Code extension
host smoke test. The editor client should work with a local developer build
without requiring publication to the Marketplace. Record the exact install
and startup workflow in `editors/vscode-helio/README.md` when implemented.

## Later milestones

Measure latency and memory on representative single-file and multi-file
programs before adding caching or incremental analysis. Design typed symbol
queries before offering completion, hover, or navigation. Add richer editor
features only when their answers come from the same checker and resolver used
for builds.

## Implementation notes

The server is `helio lsp`, a subcommand of the existing compiler executable
rather than a second separately built host binary. This keeps one editor-
independent process, avoids duplicating the hosted frontend link, and still
lets editors launch it by absolute path or `PATH`; the VS Code setting
`helio.languageServer.path` selects the `helio` executable and the client
appends `lsp`. Hosted `compiler/lsp.hlo` contains a bounded private JSON/framing parser (with the Stage 0 seed retaining `stage0/lsp.c` until SH5)
with an explicit header-size limit and rejects non-finite or unrepresentable
numeric request IDs with valid JSON-RPC errors; it never parses Helio source
itself. Protocol output is written only to stdout; diagnostics from tooling go
to stderr.

The client is authored in TypeScript at
`editors/vscode-helio/src/extension.ts` and compiled reproducibly to the
generated `editors/vscode-helio/extension.js` entry point with `npm run build`
using a pinned TypeScript dev dependency. It uses Node's child-process streams
and the VS Code API directly, rather than requiring a runtime language-client
dependency in the extension host. It forwards full-document
opens/changes/saves/closes and renders `publishDiagnostics`; the only extra
state is a status-bar indicator and startup error reporting. This preserves the
local no-Marketplace install path and avoids an external extension-host
dependency; Node.js and npm are only needed to rebuild the client from source.

The server rechecks all open documents conservatively after a 60 ms debounce,
deduplicates diagnostics, checks each open document in module mode so a
standalone file without `main` is valid, still validates `main` when present,
skips imported open modules already covered by an open root, and caches the
last non-empty payload per URI
so unchanged files are not republished. It publishes empty arrays when a file
is fixed, closed, or drops an import, includes the open-document version when
available, and negotiates UTF-16 by default with UTF-8 when a client offers
only UTF-8. Diagnostics remain the only feature; completion, hover, symbols,
formatting, and code actions are still deferred.

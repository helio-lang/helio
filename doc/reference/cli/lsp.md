# `helio lsp`

```text
helio lsp
```

Runs the Helio language server over standard input and output using LSP
JSON-RPC messages with `Content-Length` framing. Standard output is reserved for
protocol frames; diagnostics and protocol failures are logged to stderr. Header
bytes are bounded, and non-finite or unrepresentable numeric request IDs are
rejected with a JSON-RPC error response. The server checks with the compiler
frontend, reads open buffers sent by the editor as in-memory source overlays,
and never emits C or invokes a C compiler.

## Protocol support

- Lifecycle: `initialize`, `initialized`, `shutdown`, and `exit`.
- Documents: `textDocument/didOpen`, full-document `didChange`, `didSave`, and
  `didClose` for local `file://` `.hlo` documents. Incremental ranged edits are
  not supported.
- Diagnostics: `textDocument/publishDiagnostics` for open documents and any
  affected local imports, tagged with the current open-document version when
  available. Diagnostics for fixed, closed, or no-longer-imported files are
  cleared.
- Entry points: each open document is checked as a module, so a file with no
  `main` function is valid in the editor. When `main` is present, its
  signature is still validated. Build, run, emit, and `helio check` continue to
  require `main` for their root file.
- Positions: UTF-16 by default, negotiated with the client when it offers
  position encodings; UTF-8 is also supported.
- Imports: local relative imports resolve against the importing file and use
  the same overlay when that file is open. Bundled standard-library imports
  continue to come from the compiler checkout. Missing, duplicate, ambiguous,
  and cyclic imports produce diagnostics without terminating the server.
- Workspace folders are accepted; overlays and diagnostic URIs are keyed by
  resolved file paths so folders do not share source state.

The server rechecks open documents after a short debounce and discards
superseded document versions. This release provides diagnostics only:
completion, hover, definition, references, rename, formatting, and code actions
are not implemented. The local [VS Code extension](../../../editors/vscode-helio/README.md)
launches this command and renders its diagnostics.

## Example

Start the server for an editor or an LSP client. An empty stdin stream exits
cleanly.

```sh
./helio lsp < /dev/null
```

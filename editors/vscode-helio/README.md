# Helio for VS Code

This local VS Code extension provides Helio syntax highlighting and
compiler-backed diagnostics through the `helio lsp` language server. It does not
require Marketplace publication or runtime extension dependencies; the client
launches the Helio executable from the local checkout. The client is authored
in TypeScript at `src/extension.ts` and compiled reproducibly to the generated
`extension.js` entry point.

## Build and install on macOS or Linux

Build the compiler first from the Helio repository root:

```sh
make
./helio --version
```

If you change `src/extension.ts` or the checkout does not yet contain the
generated `extension.js`, build the client from the repository root with the
pinned TypeScript dev dependency:

```sh
(cd editors/vscode-helio && npm ci && npm run build)
```

Run `npm test` in `editors/vscode-helio` after `npm ci` to verify the TextMate
grammar's token scopes. Node.js and npm are only needed to rebuild the client
or run the grammar tests; VS Code loads the generated `extension.js` without
installing extension dependencies. Do not edit `extension.js` by hand.

If `$HOME/.vscode/extensions/helio` already exists, remove the previous
installation before switching methods. The same instructions work for VS Code
and compatible local builds that use `$HOME/.vscode/extensions`.

**Symlink** so changes in the checkout are picked up after a reload.

```sh
target="$HOME/.vscode/extensions/helio"
mkdir -p "$HOME/.vscode/extensions"
[ ! -e "$target" ] && [ ! -L "$target" ] &&
  ln -s "$(pwd -P)/editors/vscode-helio" "$target"
```

**Copy** to keep the installed files independent of the checkout.

```sh
target="$HOME/.vscode/extensions/helio"
mkdir -p "$HOME/.vscode/extensions"
[ ! -e "$target" ] && [ ! -L "$target" ] &&
  cp -R editors/vscode-helio "$target"
```

Open the Command Palette (macOS: `Cmd+Shift+P`, Linux: `Ctrl+Shift+P`)
and run **Developer: Reload Window**.

### Remote SSH workspaces

The language-server client runs on the SSH host with the Helio compiler. For
an unpublished extension, package a VSIX from the Helio repository root:

```sh
(cd editors/vscode-helio && npx --yes @vscode/vsce package --out /tmp/helio-local-0.0.1.vsix)
```

In the connected **SSH** VS Code window, open the Extensions view, choose
**... > Install from VSIX...**, and select that VSIX on the SSH host. Reload
the window after installation. In a workspace rooted above the Helio
repository, set `helio.languageServer.path` to the absolute path of the remote
`helio` executable. A manual symlink under `~/.vscode/extensions` on the SSH
host does not install the extension into the remote VS Code Server.

To replace an existing remote installation, find **Helio** under
**SSH: Ubuntu - Installed** (or the name of your SSH host) in the Extensions
view and choose **Uninstall**. Then use the Extensions view **...** menu to
choose **Install from VSIX...** and select the packaged file, for example
`/tmp/helio-local-0.0.1.vsix`. Make sure you do this in the connected SSH
window so the extension is installed on the remote host.

If Helio still shows **Restart Required** after **Developer: Reload Window**,
close the entire SSH VS Code window and reconnect to the host. Open a `.hlo`
file and check for **Helio: ready** in the status bar. If the server fails to
start, check **Output > Extension Host (Remote)** for an activation error and
set `helio.languageServer.path` to the absolute path of the remote `helio`
executable if it is outside the workspace root and `PATH`.

## Language server configuration

The extension launches `<helio> lsp` over stdio. It chooses the executable in
this order:

1. The `helio.languageServer.path` setting, when non-empty.
2. A `helio` executable at the root of an open workspace folder.
3. `helio` on your `PATH`.

When the repository is not on `PATH`, set the absolute path in
**Settings > Extensions > Helio > Language Server Path**, for example
`/home/you/helio/helio`, or add the checkout to `PATH`. The server receives the
document text directly from VS Code; checking does not write temporary project
files and does not invoke a C compiler.

Open a `.hlo` file and check that the status bar shows **Helio: ready** once the
handler finishes starting. Errors appear in the Problems panel and as
squiggles, including errors in open or imported local files. Fixing, closing,
or removing an import clears stale diagnostics. Only diagnostics are provided:
syntax highlighting, comments, brackets, auto-closing, and indentation continue
to come from the extension's language configuration; completion, hover,
navigation, and formatting are not implemented.

If the status bar reports a startup failure, run `./helio lsp` in a terminal to
check for an immediate launch error and confirm that
`helio.languageServer.path` points to the built executable.

### If Helio is missing from the language picker

VS Code can discover manually linked or copied extensions in the **Default**
profile while your workspace uses a different profile. Open a window with
**File > New Window with Profile > Default**, open **Extensions**, and search
for `@installed helio`. From Helio's gear menu, choose **Apply Extension to
all Profiles**, then reload the project window. This shares just the Helio
extension across profiles.

## Current language server capabilities

- Compiler diagnostics appear in the Problems panel and as editor squiggles.
  The server checks source in memory without generating C or invoking `cc`.
- Open, change, save and close events trigger or clear diagnostics. Changes
  send the full document. Checks are debounced and stale results are discarded.
- Local imports use the importing file's directory and open buffer contents.
  Missing, duplicate, ambiguous and cyclic imports produce diagnostics.
  Bundled standard library imports are also supported.
- Open files are checked as modules, so library and compiler modules without
  `main` do not report `missing main function`. If `main` is present, its
  signature is still checked; `helio build`, `run`, `emit-c`, and `check`
  continue to require an entry point for their root file.
- Diagnostics update for affected imported files and clear when errors or
  imports are removed. The server supports UTF-16 and UTF-8 positions.

The server currently provides diagnostics only. Completion, hover, go to
definition, references, rename, formatting and code actions are not implemented.
Syntax highlighting and bracket behavior come from the extension itself.
See the [LSP command reference](https://github.com/helio-lang/helio/blob/main/doc/reference/cli/lsp.md) for protocol details.

## Syntax features

The editor highlights and toggles Helio's `//` line comments and
`/* ... */` block comments. Highlighting also covers string interpolation,
`arena` blocks, `owned[T]` and `view[T]` annotations, and `import math;`.
For recoverable errors it highlights `option[T]`, `result[T, E]`, and typed
`map[K, V]` and `set[K]` annotations,
`tag` constructors, and variant names and payload bindings in one-level and
nested `match` arms. Fieldless `enum` declarations and `Type.case` enum
accesses are highlighted in declarations, expressions, and match arms.
It also highlights `stream` scopes, including the contextual `read`, `write`,
and `append` modes immediately after `stream` and the `as` separator before
the scope binding, while keeping those spellings as ordinary identifiers
elsewhere. It also highlights qualified bundled-module calls including `hash.key`,
`map.set`, and `set.add`. It highlights `io.Stream` and the typed and scoped I/O operations
`open_read`, `open_write`, `open_append`, `stream_read_line`, `stream_write`,
and `stream_close`. Parenthesis-free zero-argument receiver calls such as
`.parse_int`, `.capacity`, `.pop`, `.len`, `.abs`, and `.sqrt` are highlighted
after the dot. Effect annotations highlight `@uses` and `@provides` before
optional `pub`/`native`/`func` declaration modifiers, along with their
comma-separated effect names (`console`, `filesystem`, `process`, and `clock`).
Those effect names keep normal identifier highlighting outside annotation
lists, such as in bindings, function names, comments, and strings. Partial
annotations still highlight their label without leaking into the following
declaration or treating unknown effect spellings as effects.

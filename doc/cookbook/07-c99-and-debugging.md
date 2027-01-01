# 07 · C99, diagnostics, and bootstrap

`helio emit-c file.hlo` type-checks a program and writes generated C99 to standard output without invoking a C compiler. `helio build` invokes the native compiler; `helio run` builds a temporary executable, runs it, and cleans it up. Generated programs include the small runtime in [`runtime/helio_rt.h`](../../runtime/helio_rt.h).

## Look behind a native executable

You do not need to understand C to use Helio, but seeing the translation
helps explain how a compiled language works. Start with the following program:

```helio
import io;

@uses console
func main() {
    val n = 5;
    val label = if n > 0 { "positive"; } else { "other"; };
    io.println(label);
}
```

```text
positive
```

Save it as `program.hlo`. Run `./helio emit-c program.hlo` and look for the
generated `h_f_main` function. C99 does not have Helio's block-based conditional
expressions, so Helio emits an ordinary C `if`, assigns the selected value
into a compiler-generated temporary, then uses that temporary to initialize
the binding. Generated names and details may change as the compiler evolves, but the
backend follows a few stable rules worth knowing when reading its output. It
emits only functions and types reachable from `main`; imported `pub`
declarations that your program never calls are omitted. Function and type names
encode module identity, declaration name and concrete generic arguments rather
than numeric allocation ids, declarations are sorted deterministically, and
compiler-generated temporaries are numbered from one inside each function.
Discarded assignment statements still perform their store and side effects but
do not read the stored result back, and branch or aggregate temporaries omit
zero initialization only when every path assigns them first. Checked integer
arithmetic is always retained, so division, remainder, shifts and uneven
overflow boundaries still trap at runtime with the source location and caret.

Runtime trap messages in generated C use logical paths: the root file's
basename, local imports relative to the root directory, and
`stdlib/<name>.hlo` for bundled modules. That keeps developer directory layouts
out of release binaries and makes generated C reproducible across checkouts.
Pass `--strip-paths` to `build`, `run`, `emit-c`, or `check` when you also want
frontend compiler diagnostics to use those logical paths:

```sh
./helio emit-c program.hlo --strip-paths
```

The generated C is an implementation detail, not an interface for calling
arbitrary C functions from `.hlo` source: public C ABI interoperability is
still planned.

## Learn to read a diagnostic

If the compiler rejects source, read the first line for the filename, line,
column, and reason, then look at the caret on the following line. For example,
save `func main() { if 3 { io.println(1); } }` as `bad.hlo` and try
`./helio emit-c bad.hlo`. The diagnostic message is
`type mismatch: expected bool, got int`, with the caret pointing to `3`.
Replace it with a boolean condition like `3 != 0`. This is a language error,
not a C compiler failure. Unlike runtime traps, it occurs before an executable
is produced.

Frontend errors include a file, line, column, reason, source line, and caret underline. They occur before C compilation. To diagnose a compiler issue, reduce it to a small `.hlo` file, inspect `emit-c`, then compile its output with strict C flags:

```sh
./helio emit-c program.hlo > /tmp/program.c
cc -std=c99 -Wall -Wextra -Werror -pedantic -I runtime /tmp/program.c \
    -o /tmp/program -lm
/tmp/program
```

The `-lm` flag is needed when the source imports `math`. For native memory
diagnostics, use a C compiler wrapper that adds `-fsanitize=address` or
`-fsanitize=undefined` and run `sh tests/bootstrap.sh` with `CC` set to that
wrapper.

For ordinary development you can use the [VS Code syntax extension](../../editors/vscode-helio/README.md)
to highlight `.hlo` source. Highlighting is not a substitute for compiler
diagnostics, and the compiler remains the authority on which source is valid.

### Debug a type error and a runtime trap

The [type error](../../tests/fixtures/diagnostics/type_error.hlo) uses an integer where
`if` needs a boolean. Run `./helio emit-c tests/fixtures/diagnostics/type_error.hlo`.
The diagnostic begins with the path and `3:8`, the line and column. The
caret identifies the `3`. Change the condition to `3 != 0` in a scratch copy.

The [empty array program](../../tests/fixtures/diagnostics/empty_array.hlo) builds, then
traps when it tries to pop an element from an empty array. The message is
`cannot pop an empty array` at line 5, column 15. Check the length before
popping. Run the checks with `sh tests/book-diagnostics.sh` to verify the
messages, source lines, carets and exit statuses. Keep the invalid files
separate from programs expected to run successfully.

### Check a program from the shell

Run `sh tests/book-projects.sh` from the repository root. The script builds
programs in a temporary directory and compares stdout, stderr and exit status.
Its `check` function captures the status with `|| status=$?` so an expected
failure can be inspected while `set -e` is active. It writes the expected
streams to files and uses `diff` to compare them. A mismatch stops the script.
For example, an invalid expense should produce status 1, an empty stdout
and a line-specific stderr message. Change a copy of the expected message
and predict which comparison will fail.

### Check a program without building

`./helio check file.hlo` runs the same frontend as `build`, `run`, and
`emit-c`, but stops after checking. It does not generate C, invoke the C
compiler, or write an executable. That makes it a quick way to validate a
program while editing or before committing a change. See the
[`check` reference](../reference/cli/check.md) for the exact exit statuses.

Check the greeting example first. A successful check prints nothing and exits
with status `0`.

```sh
./helio check doc/examples/basics/hello_world.hlo
```

Now check the deliberately invalid [type error](../../tests/fixtures/diagnostics/type_error.hlo)
from earlier. The diagnostic is the same one `emit-c` prints, and the command
exits with status `1`.

```sh
./helio check tests/fixtures/diagnostics/type_error.hlo
```

```text
tests/fixtures/diagnostics/type_error.hlo:3:8: error: type mismatch: expected bool, got int
    if 3 { io.println(1); }
       ^
```

An unreadable root file or internal host failure exits with status `2`, while
source errors use status `1`. Standard output stays empty in all cases. Local
imports are checked recursively, so an error in an imported `.hlo` file reports
that imported file's path.

### See diagnostics in VS Code

The local [VS Code extension](../../editors/vscode-helio/README.md) starts
`./helio lsp` and forwards your open `.hlo` buffers to the compiler checker.
Build the compiler with `make`, install the extension using the instructions in
its README, and set `helio.languageServer.path` to the checkout's `helio`
executable if it is not on `PATH`. When the status bar shows **Helio: ready**,
open a `.hlo` file and introduce the same `if 3` condition. The error appears
in the Problems panel and as a squiggle on `3`. Fix it to `3 != 0` and save or
edit the buffer; the diagnostic disappears. Unsaved changes in an open imported
file are checked too, and closing or fixing a file clears its stale
diagnostics. The editor checks each open file as a module: a reusable file
without `main` is valid there, while `helio build`, `run`, `emit-c`, and
`check` still require `main` for the program they are given.

This first integration is diagnostics-only. It does not implement completion,
hover, go-to-definition, rename, formatting, or code actions; see
[`helio lsp`](../reference/cli/lsp.md) for the protocol slice and the extension
README for shortcut and troubleshooting details. The editor client only
launches the server and displays its diagnostics; the real Helio frontend
remains the authority on what is valid.

## Understand bootstrap stages

Helio is self-hosted: a bootstrap-only C Stage 0 seed builds a Helio Stage 1
compiler, and Stage 1 builds an identical Stage 2. The hosted compiler
implements the lexer, parser, checker, semantic/layout and context policy,
ordered C99 emission, source/module loading, check, LSP, and CLI dispatch in
Helio; the narrow C runtime host shim supplies storage marshalling, the
output stream buffer, the request error guard, and OS services. Stage 0 accepts
only the concrete language subset used by one root plus the bundled compiler
imports in internal mode, and rejects local modules, public CLI commands, check,
LSP, and unused language forms. The bootstrap script also machine-verifies the
reviewed C header allowlists and hosted compiler include/dependency surface. Run
`make test` for Stage 1
and `./helio bootstrap-check` (or `sh tests/bootstrap.sh`) to compare hosted
Stages 1 and 2 across the full suite and compiler C. See
[Getting started](00-getting-started.md) for the build sequence and
[compiler internals](../internals/README.md) if you want to understand the implementation.

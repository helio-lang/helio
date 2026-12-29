# 07 · C99, diagnostics, and bootstrap

`helio emit-c file.hlo` type-checks a program and writes generated C99 to standard output without invoking a C compiler. `helio build` invokes the native compiler; `helio run` builds a temporary executable, runs it, and cleans it up. Generated programs include the small runtime in [`runtime/helio_rt.h`](../../runtime/helio_rt.h).

## Look behind a native executable

You do not need to understand C to use Helio, but seeing the translation
helps explain how a compiled language works. Start with the following program:

```helio
import io;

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
the binding. Generated names and details may change as the compiler evolves.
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

The [type error](projects/diagnostics/type_error.hlo) uses an integer where
`if` needs a boolean. Run `./helio emit-c doc/cookbook/projects/diagnostics/type_error.hlo`.
The diagnostic begins with the path and `2:8`, the line and column. The
caret identifies the `3`. Change the condition to `3 != 0` in a scratch copy.

The [empty array program](projects/diagnostics/empty_array.hlo) builds, then
traps when it tries to pop an element from an empty array. The message is
`cannot pop an empty array` at line 4, column 9. Check the length before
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

## Understand bootstrap stages

Helio is partially self-hosted: the C Stage 0 seed builds a Helio Stage 1
compiler, and Stage 1 builds Stage 2. The hosted compiler implements the lexer,
parser, checking policy, and parts of emission and orchestration in Helio; C
still provides internal storage, other lowering, and host services. Run
`make test` for Stage 1 and `./helio bootstrap-check` (or `sh tests/bootstrap.sh`)
to compare stages' generated C, diagnostics, and native behavior. See
[Getting started](00-getting-started.md) for the build sequence and
[compiler internals](../internals/README.md) if you want to understand the implementation.

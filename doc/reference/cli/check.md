# `helio check`

```text
helio check file.hlo [--strip-paths]
```

Parses and type-checks a root program and its resolved imports without
generating C99, invoking a C compiler, or writing an executable. The checker
uses the same frontend as `build`, `run`, and `emit-c`, so the first source
diagnostic has the same path, line, column, message, source line, and caret.
Pass `--strip-paths` to render diagnostics with logical paths: the root source
basename, local imports relative to the root directory, and
`stdlib/<name>.hlo` for bundled modules.
Local source modules and bundled standard-library imports are checked
recursively; missing, duplicate, ambiguous, and cyclic imports fail before any
native tooling runs.

A successful check prints nothing and exits with status `0`. A source error
prints the normal `path:line:column: error: message` diagnostic to stderr and
exits with status `1`. An unreadable root file or internal host failure prints a
diagnostic to stderr and exits with status `2`. Standard output stays empty.
`helio check` reads files from disk; in-memory editor buffers are handled by
[`helio lsp`](lsp.md).

## Example

From the repository root, validate the [greeting](../../examples/basics/hello_world.hlo)
without building an executable. The command exits silently with status `0`.

```sh
./helio check doc/examples/basics/hello_world.hlo
```

This fails with status `1` and reports the type error in the cookbook
[diagnostic example](../../../tests/fixtures/diagnostics/type_error.hlo).

```sh
./helio check tests/fixtures/diagnostics/type_error.hlo
```

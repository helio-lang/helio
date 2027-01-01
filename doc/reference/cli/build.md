# `helio build`

```text
helio build file.hlo -o output [--strip-paths]
```

Parses, type-checks, emits C99, invokes the configured C compiler, and writes
a native executable. Frontend errors prevent C compilation.

Generated C runtime trap diagnostics always use logical diagnostics paths
(the root file's basename, local imports relative to the root directory, and
`stdlib/<name>.hlo` for bundled modules) so executables do not embed developer
directory layouts. Pass `--strip-paths` to also render frontend compiler
diagnostics with those logical paths. Source loading still uses the original
paths.

## Example

From the repository root, build the [greeting](../../examples/basics/hello_world.hlo) and run it to print `Hello, Helio!`.

```sh
./helio build doc/examples/basics/hello_world.hlo -o hello
./hello
```

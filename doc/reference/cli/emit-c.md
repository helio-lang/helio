# `helio emit-c`

```text
helio emit-c file.hlo [--strip-paths]
```

Type-checks a program and writes generated C99 to stdout without invoking a C
compiler. Compile output independently with C99 headers from `runtime/` and
link `-lm` when using C math functions.

Emitted C contains only reachable functions and types, uses stable
module-qualified identifiers and function-local temporary numbers, and renders
runtime trap diagnostics with logical project-relative and bundled-module
paths. Pass `--strip-paths` to apply the same logical paths to frontend
diagnostics.

## Example

Redirect the generated source for the [greeting](../../examples/basics/hello_world.hlo) to a file for inspection. This replaces `hello.c`.

```sh
./helio emit-c doc/examples/basics/hello_world.hlo > hello.c
```

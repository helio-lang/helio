# `helio run`

```text
helio run file.hlo [--strip-paths]
```

Builds a temporary native executable, runs it without extra program arguments,
and removes the temporary executable afterward. Generated runtime trap
diagnostics use logical project-relative and bundled-module paths; pass
`--strip-paths` to use those paths in frontend diagnostics as well.

## Example

Run the [greeting](../../examples/basics/hello_world.hlo) from the repository root to print `Hello, Helio!`.

```sh
./helio run doc/examples/basics/hello_world.hlo
```

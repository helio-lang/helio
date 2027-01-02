# Modules

`import math;` exposes the standard math API through `math.`; `import path;`
exposes the bundled [path functions](path-library.md) through `path.`.
`import io;` exposes the [I/O library](io-library.md) through `io.`.
`import process;` exposes the [process library](process-library.md) through `process.`.
`import hash;` exposes deterministic [key hashing](hash-library.md) through `hash.`.
`import map;` exposes typed [map](map-library.md) operations through `map.`.
`import set;` exposes typed [set](set-library.md) operations through `set.`.
`arena`, `array`, `buffer`, and `text` also require imports and qualified calls. Global standard-library aliases have been removed. A local import loads a
file-relative `.hlo` module and exposes its `pub` declarations through a
basename namespace. Imports are recursive but acyclic; there is no package
manager, runtime loader, or module initialization phase. Qualified calls on a
local module basename take precedence over built-in receiver names, so
`tools.byte(1)` calls the imported module export.

## Example

Save this declaration in `tools.hlo`. The `pub` modifier makes `twice` visible outside the file.

```helio
pub func twice(n: int) -> int {
    n * 2;
}
```

Save the caller beside it in `main.hlo`. Running `helio run main.hlo` prints `8`.
The prefix `tools` comes from the imported filename.

```helio
import io;

import "./tools.hlo";

@uses console
func main() {
    io.println(tools.twice(4));
}
```

[Complete example](../../examples/modules/main.hlo)

Public [fieldless enums](../keywords/enum.md), generic functions, and
[value structs](../types/structs.md#generic-value-structs) follow the same visibility rule.
A public `Mode` in `tools.hlo` is named `tools.Mode` as a type and `tools.Mode.read`
for a case; a private enum cannot be named from the importer. A public `Box[T]` in `tools.hlo` can be
constructed as `tools.Box[int] { value: 4 }` and named as `tools.Box[int]`
in a type annotation. A public generic function uses the qualified call
`tools.make(4)`; its type arguments are inferred. Private generic declarations
cannot be used from the importer. See the
[generic module example](../../examples/modules/generic_main.hlo).

Imports alone carry no effect, and a pure imported module needs no annotation.
A call to an imported function is checked against that function's exported
effect contract, so callers must cover the effects of their dependencies.
Bundled libraries must be imported by their canonical module name; relative
paths to bundled files are rejected. User modules cannot declare
`@provides`; see [function effect contracts](effect-contracts.md).

Imports are scoped to their source file. A library imported by a dependency is
not automatically available to the importer. Math may be imported in local
modules as well as the root source; each file uses its own import.

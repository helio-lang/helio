# `import`

Loads a bundled standard-library module or a file-relative Helio module before declarations.

```text
import math;
import path;
import io;
import process;
import arena;
import array;
import buffer;
import text;
import hash;
import map;
import set;
import "./relative/file.hlo";
```

Imports appear before the first declaration. Bundled modules use their
module name as a prefix: `math.sqrt(4.0)`, `path.join("a", "b")`, `io.println("Hello")`, `process.arg_count()`, `hash.key(42)`, `map.new()`, and `set.new()`.
Unqualified standard-library aliases have been removed; see the
[math library](../concepts/math-library.md).
Imports alone carry no effect; effect requirements belong to called functions.
Bundled libraries must be imported by their canonical module name (relative
paths to bundled files are rejected) so trusted provider identity comes from
the compiler-resolved library. See
[function effect contracts](../concepts/effect-contracts.md).
Bundled imports work from any source directory. Local paths begin with `./` or
`../`, end in `.hlo`, and resolve from the importing file. They are checked
once, cannot form cycles, and expose only `pub` declarations through the file
basename namespace. Only the root file may define `main`.

See [modules](../concepts/modules.md).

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

# `pub`

Exports a top-level function, struct, or fieldless enum from a local module. Bundled `io` and
`process` also use `pub native func` for checked runtime bindings; see
[`native`](native.md).

```text
pub func name(...) ...
pub struct Name { ... }
pub enum Name { ... }
```

Imported declarations are private unless marked `pub`, and callers select them
with the module basename: `tools.format(...)`. `pub` is not valid for local
bindings or imports. Public functions export their
[effect contracts](../concepts/effect-contracts.md) to importers; user modules
cannot declare [`@provides`](provides.md). See [modules](../concepts/modules.md).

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

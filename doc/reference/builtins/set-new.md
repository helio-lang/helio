# `set.new`

`set.new() -> set[K]`

`set.new(memory: arena) -> set[K]`

The explicit type-argument form `set.new[K]` selects the key type directly,
with an optional arena argument. With no explicit type argument, `K` comes
from an expected set type such as a binding annotation, parameter, or return
type. Calls use positional arguments only. An omitted arena uses automatic
function or iteration storage; an explicit `memory` argument allocates the
set, its members, and copied keys in that arena.

The key type must be `int`, `bool`, `string`, or a fieldless `enum`; unsupported
types are rejected before C generation with the shared key diagnostic. The
result is a move-only set handle associated with its backing arena, so
ordinary escape and fresh-return rules apply.

```helio
import set;
import io;

@uses console
func main() {
    val empty: set[string] = set.new();
    var built: set[string] = set.new[string]();
    set.add(built, "one");
    io.println(set.len(empty));
    io.println(set.len(built));
    arena scratch {
        val local: set[int] = set.new(scratch);
        io.println(set.len(local));
    }
}
```

This prints `0`, `1`, `0`. See the [set library](../concepts/set-library.md)
and [sets type reference](../types/sets.md).

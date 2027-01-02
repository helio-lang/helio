# `map.new`

`map.new() -> map[K, V]`

`map.new(memory: arena) -> map[K, V]`

The explicit type-argument forms `map.new[K, V]` select the key and value
types directly, with an optional arena argument. With no explicit type
arguments, `K` and `V` come from an expected map type such as a binding
annotation, parameter, or return type. Calls use positional arguments only. An omitted arena uses automatic function or
iteration storage; an explicit `memory` argument allocates the map, its
entries, and copied keys/values in that arena.

The key type must be `int`, `bool`, `string`, or a fieldless `enum`; the value
type must be a copyable non-scoped value type. Unsupported types are rejected
before C generation. The result is a move-only map handle associated with its
backing arena, so ordinary escape and fresh-return rules apply.

```helio
import map;
import io;

@uses console
func main() {
    val empty: map[string, int] = map.new();
    var built: map[string, int] = map.new[string, int]();
    map.set(built, "one", 1);
    io.println(map.len(empty));
    io.println(map.len(built));
    arena scratch {
        val local: map[int, int] = map.new(scratch);
        io.println(map.len(local));
    }
}
```

This prints `0`, `1`, `0`. See the [map library](../concepts/map-library.md)
and [maps type reference](../types/maps.md).

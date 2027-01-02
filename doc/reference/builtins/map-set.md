# `map.set`

`map.set(m: map[K, V], key: K, value: V) -> bool`

Inserts or updates one entry. The first argument must name a live mutable
`var` map binding; map mutation through a `val` binding is rejected before C
generation. Arguments use positional form only and evaluate left to right.

A new key is snapped into the map's backing arena: scalar/enum keys are stored
by value, string keys copy their bytes, and text-bearing values copy their
active string leaves. Insertion appends the new entry to iteration order and
returns `true`. An existing equal key keeps its original stored key bytes and
position, replaces only the associated value with a fresh snapshot, and
returns `false`. `map.set` never creates duplicates. The key/value types must
match `K` and `V` exactly.

```helio
import map;
import io;

@uses console
func main() {
    var counts: map[string, int] = map.new();
    io.println(map.set(counts, "a", 1));
    io.println(map.set(counts, "b", 2));
    io.println(map.set(counts, "a", 3));
    io.println(map.len(counts));
}
```

This prints `true`, `true`, `false`, `2`. See
[map.get](map-get.md), the [map library](../concepts/map-library.md), and the
[maps type reference](../types/maps.md).

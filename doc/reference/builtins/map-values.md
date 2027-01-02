# `map.values`

`map.values(m: map[K, V]) -> owned[V]`

`map.values(m: map[K, V], memory: arena) -> owned[V]`

Returns a fresh `owned[V]` array containing every value in insertion order.
The omitted-arena form follows automatic storage and fresh-return rules; the
two-argument form uses the explicit arena. The map expression is borrowed only
for the call and is not moved. The snapshot is independent of later map
changes. Active text inside copied values is copied into the snapshot array's
arena, so it remains valid after the map's arena ends. Empty maps produce an
empty array.

```helio
import map;
import io;

@uses console
func main() {
    var m: map[int, string] = map.new();
    map.set(m, 2, "two");
    map.set(m, 1, "one");
    map.set(m, 2, "second");
    val values = map.values(m);
    map.clear(m);
    for value in values { io.println(value); }
}
```

This prints `second` then `one`. See [map.keys](map-keys.md), the
[map library](../concepts/map-library.md), and the
[maps type reference](../types/maps.md).

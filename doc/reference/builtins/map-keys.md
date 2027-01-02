# `map.keys`

`map.keys(m: map[K, V]) -> owned[K]`

`map.keys(m: map[K, V], memory: arena) -> owned[K]`

Returns a fresh `owned[K]` array containing every key in insertion order. The
omitted-arena form uses automatic function or iteration storage or caller
result storage under the normal fresh-return rules; the two-argument form uses
the explicit arena. The map expression is borrowed only while the snapshot is
built and is not moved. The snapshot is independent: later map updates,
removals, clearing, or arena exits do not affect it. String keys are copied
byte for byte into the snapshot array's arena. Empty maps produce an empty
array; iterating it with `for key in map.keys(m)` is the supported map
iteration form.

```helio
import map;
import io;

@uses console
func main() {
    var m: map[string, int] = map.new();
    map.set(m, "first", 1);
    map.set(m, "second", 2);
    val keys = map.keys(m);
    map.clear(m);
    for key in keys { io.println(key); }
}
```

This prints `first` then `second`. See
[map.values](map-values.md), the [map library](../concepts/map-library.md), and
the [maps type reference](../types/maps.md).

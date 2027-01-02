# `map.clear`

`map.clear(m: map[K, V]) -> void`

Removes every entry from the map. The map argument must name a live mutable
`var` map binding. The handle remains usable and storage already allocated in
the backing arena is retained for reuse until arena teardown. After clearing,
`map.len` is `0`, lookups return absence, and later insertions begin a fresh
insertion order. Clearing an empty map is allowed.

```helio
import map;
import io;

@uses console
func main() {
    var m: map[string, int] = map.new();
    map.set(m, "a", 1);
    map.set(m, "b", 2);
    map.clear(m);
    io.println(map.len(m));
    map.set(m, "c", 3);
    for key in map.keys(m) { io.println(key); }
}
```

This prints `0` then `c`. See the
[map library](../concepts/map-library.md).

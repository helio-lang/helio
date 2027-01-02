# `map.get`

`map.get(m: map[K, V], key: K) -> option[V]`

Looks up `key` using the map's fixed key equality and hash contract. It
evaluates the map expression and key once, borrows both for the call, and does
not move or mutate the map. A missing key returns `none` without trapping; a
present key returns `some(value)` containing an independent copy of the stored
value. Active text in the returned value is copied into ordinary automatic or
result storage, so the option remains valid after the map is changed or its
arena ends. The key argument type must match `K` exactly.

```helio
import map;
import io;

@uses console
func main() {
    var scores: map[string, int] = map.new();
    map.set(scores, "Ada", 10);
    match map.get(scores, "Ada") {
        some(value) { io.println(value); }
        none { io.println(-1); }
    }
    match map.get(scores, "missing") {
        some(value) { io.println(value); }
        none { io.println(-1); }
    }
}
```

This prints `10` then `-1`. See the [map library](../concepts/map-library.md).

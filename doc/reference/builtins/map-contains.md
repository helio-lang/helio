# `map.contains`

`map.contains(m: map[K, V], key: K) -> bool`

Returns whether the map has an entry equal to `key`. It borrows the map and
key only for the call, does not move or mutate the map, and never traps for a
missing key. The key argument type must match `K` exactly. Equality and
hashing follow the map key contract, including byte-exact strings with
embedded NUL bytes.

```helio
import map;
import io;

@uses console
func main() {
    var seen: map[int, bool] = map.new();
    map.set(seen, 7, true);
    io.println(map.contains(seen, 7));
    io.println(map.contains(seen, 8));
}
```

This prints `true` then `false`. See the
[map library](../concepts/map-library.md).

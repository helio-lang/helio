# `map.len`

`map.len(m: map[K, V]) -> int`

Returns the number of entries in `m`. It evaluates the map expression once,
borrows the handle for the call, and does not move it. The zero-argument
property form `m.len` is equivalent for a map handle. An empty map returns `0`.

```helio
import map;
import io;

@uses console
func main() {
    var m: map[int, bool] = map.new();
    io.println(map.len(m));
    map.set(m, 1, true);
    io.println(m.len);
}
```

This prints `0` then `1`. See the [map library](../concepts/map-library.md).

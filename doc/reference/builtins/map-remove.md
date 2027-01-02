# `map.remove`

`map.remove(m: map[K, V], key: K) -> bool`

Removes the entry whose key equals `key` and returns `true`, or returns
`false` without trapping when the key is absent. The map argument must name a
live mutable `var` map binding. The key type must match `K` exactly. Removal
preserves the insertion order of all remaining entries; reinserting the same
key later appends it at the end. Stored key/value bytes remain in the backing
arena until arena teardown, and no borrowed pointers to removed storage are
exposed.

```helio
import map;
import io;

@uses console
func main() {
    var m: map[int, int] = map.new();
    map.set(m, 1, 10);
    map.set(m, 2, 20);
    io.println(map.remove(m, 1));
    io.println(map.remove(m, 1));
    for key in map.keys(m) { io.println(key); }
}
```

This prints `true`, `false`, `2`. See the
[map library](../concepts/map-library.md).

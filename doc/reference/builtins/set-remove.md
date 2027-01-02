# `set.remove`

`set.remove(s: set[K], key: K) -> bool`

Removes the member equal to `key` and returns `true`, or returns `false`
without trapping when the key is absent. The set argument must name a live
mutable `var` set binding. The key type must match `K` exactly. Removal
preserves the insertion order of all remaining members; re-adding the same key
later appends it at the end. Stored key bytes remain in the backing arena
until arena teardown, and no borrowed pointers to removed storage are exposed.

```helio
import set;
import io;

@uses console
func main() {
    var s: set[int] = set.new();
    set.add(s, 1);
    set.add(s, 2);
    io.println(set.remove(s, 1));
    io.println(set.remove(s, 1));
    for value in set.items(s) { io.println(value); }
}
```

This prints `true`, `false`, `2`. See the
[set library](../concepts/set-library.md).

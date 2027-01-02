# `set.insert`

`set.insert(s: set[K], key: K) -> bool`

Equivalent spelling of [`set.add`](set-add.md): requires a live `var` set
binding, snapshots a new string key into the set arena, appends a new member
to insertion order, returns `true` for a new key, and preserves the original
stored key and position while returning `false` for an existing key.

```helio
import set;
import io;

@uses console
func main() {
    var s: set[int] = set.new();
    io.println(set.insert(s, 1));
    io.println(set.insert(s, 1));
    for value in set.items(s) { io.println(value); }
}
```

This prints `true`, `false`, `1`. See the
[set library](../concepts/set-library.md) and
[sets type reference](../types/sets.md).

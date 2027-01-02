# `set.add`

`set.add(s: set[K], key: K) -> bool`

Adds one member. The first argument must name a live mutable `var` set
binding; set mutation through a `val` binding is rejected before C generation.
Arguments use positional form only and evaluate left to right.

A new key is snapped into the set's backing arena: scalar and enum keys are
stored by value, and string keys copy their bytes. Insertion appends the new
member to iteration order and returns `true`. An existing equal key keeps its
original stored key bytes and position and returns `false`. `set.add` never
creates duplicates. The key type must match `K` exactly.
[`set.insert`](set-insert.md) is an equivalent spelling.

```helio
import set;
import io;

@uses console
func main() {
    var s: set[string] = set.new();
    io.println(set.add(s, "a"));
    io.println(set.add(s, "b"));
    io.println(set.add(s, "a"));
    io.println(set.len(s));
}
```

This prints `true`, `true`, `false`, `2`. See
[set.contains](set-contains.md), the [set library](../concepts/set-library.md),
and the [sets type reference](../types/sets.md).

# `set.clear`

`set.clear(s: set[K]) -> void`

Removes every member from the set. The set argument must name a live mutable
`var` set binding. The handle remains usable and storage already allocated in
the backing arena is retained for reuse until arena teardown. After clearing,
`set.len` is `0`, `set.contains` returns `false`, and later insertions begin a
fresh insertion order. Clearing an empty set is allowed.

```helio
import set;
import io;

@uses console
func main() {
    var s: set[string] = set.new();
    set.add(s, "a");
    set.add(s, "b");
    set.clear(s);
    io.println(set.len(s));
    set.add(s, "c");
    for value in set.items(s) { io.println(value); }
}
```

This prints `0` then `c`. See the
[set library](../concepts/set-library.md).

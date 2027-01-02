# `set.to_array`

`set.to_array(s: set[K]) -> owned[K]`

`set.to_array(s: set[K], memory: arena) -> owned[K]`

Equivalent spelling of [`set.items`](set-items.md): returns an independent
fresh `owned[K]` array of all members in insertion order, copying string keys
into the snapshot arena. The set is borrowed only for the call and is not
moved.

```helio
import set;
import io;

@uses console
func main() {
    var s: set[string] = set.new();
    set.add(s, "a");
    set.add(s, "b");
    val items = set.to_array(s);
    for value in items { io.println(value); }
}
```

This prints `a` then `b`. See the
[set library](../concepts/set-library.md) and
[sets type reference](../types/sets.md).

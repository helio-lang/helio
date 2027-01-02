# `set.values`

`set.values(s: set[K]) -> owned[K]`

`set.values(s: set[K], memory: arena) -> owned[K]`

Equivalent spelling of [`set.items`](set-items.md): returns an independent
fresh `owned[K]` array of all members in insertion order, copying string keys
into the snapshot arena. The set is borrowed only for the call and is not
moved.

```helio
import set;
import io;

@uses console
func main() {
    var s: set[int] = set.new();
    set.add(s, 2);
    set.add(s, 1);
    val values = set.values(s);
    set.clear(s);
    for value in values { io.println(value); }
}
```

This prints `2` then `1`. See the
[set library](../concepts/set-library.md) and
[sets type reference](../types/sets.md).

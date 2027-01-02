# `set.items`

`set.items(s: set[K]) -> owned[K]`

`set.items(s: set[K], memory: arena) -> owned[K]`

Returns a fresh `owned[K]` array containing every member in insertion order.
The omitted-arena form uses automatic function or iteration storage or caller
result storage under the normal fresh-return rules; the two-argument form uses
the explicit arena. The set expression is borrowed only while the snapshot is
built and is not moved. The snapshot is independent: later set additions,
removals, clearing, or arena exits do not affect it. String keys are copied
byte for byte into the snapshot array's arena. Empty sets produce an empty
array; iterating `for value in set.items(s)` is the supported set iteration
form.

```helio
import set;
import io;

@uses console
func main() {
    var s: set[string] = set.new();
    set.add(s, "first");
    set.add(s, "second");
    val items = set.items(s);
    set.clear(s);
    for value in items { io.println(value); }
}
```

This prints `first` then `second`. See
[set.values](set-values.md), [set.to_array](set-to-array.md), the
[set library](../concepts/set-library.md), and the
[sets type reference](../types/sets.md).

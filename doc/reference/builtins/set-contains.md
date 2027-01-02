# `set.contains`

`set.contains(s: set[K], key: K) -> bool`

Returns whether the set has a member equal to `key`. It borrows the set and
key only for the call, does not move or mutate the set, and never traps for a
missing key. The key argument type must match `K` exactly. Equality and
hashing follow the shared map/set key contract, including byte-exact strings
with embedded NUL bytes.

```helio
import set;
import io;

@uses console
func main() {
    var seen: set[int] = set.new();
    set.add(seen, 7);
    io.println(set.contains(seen, 7));
    io.println(set.contains(seen, 8));
}
```

This prints `true` then `false`. See the
[set library](../concepts/set-library.md).

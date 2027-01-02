# `set.len`

`set.len(s: set[K]) -> int`

Returns the number of members in `s`. It evaluates the set expression once,
borrows the handle for the call, and does not move it. The zero-argument
property form `s.len` is equivalent for a set handle. An empty set returns
`0`.

```helio
import set;
import io;

@uses console
func main() {
    var s: set[int] = set.new();
    io.println(set.len(s));
    set.add(s, 1);
    io.println(s.len);
}
```

This prints `0` then `1`. See the [set library](../concepts/set-library.md).

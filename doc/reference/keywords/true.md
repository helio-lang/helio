# `true`

The lowercase boolean literal for truth. Its type is `bool`, not `int`.

```helio
import io;

@uses console
func main() {
    val ready: bool = true;
    io.println(ready);
}
```

This prints `true`. The same binding can serve as an `if` condition.

[Complete example](../../examples/basics/primitive_values_and_scopes.hlo)

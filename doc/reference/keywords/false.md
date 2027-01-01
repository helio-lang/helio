# `false`

The lowercase boolean literal for falsity. Its type is `bool`, not `int`.

```helio
import io;

@uses console
func main() {
    val ready: bool = false;
    io.println(!ready);
}
```

`!` negates the value, so this prints `true`.

[Complete example](../../examples/basics/primitive_values_and_scopes.hlo)

# `break`

Exits the nearest enclosing loop.

```text
break ";"
```

It is valid only inside a loop, has no label or value, and requires a
semicolon. Arenas crossed by the transfer are torn down.

```helio
import io;

@uses console
func main() {
    for i in 0..3 {
        if i == 1 { break; }
        io.println(i);
    }
    for value in [10, 20, 30] {
        if value == 20 { break; }
        io.println(value);
    }
}
```

Only `0` and `10` print. Each loop ends when its condition or iteration is
reached.

[Complete example](../../examples/control-flow/condition_loops_and_loop_control.hlo)

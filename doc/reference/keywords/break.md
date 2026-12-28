# `break`

Exits the nearest enclosing loop.

```text
break ";"
```

It is valid only inside a loop, has no label or value, and requires a
semicolon. Arenas crossed by the transfer are torn down.

```helio
import io;

func main() {
    for i in 0..3 {
        if i == 1 { break; }
        io.println(i);
    }
}
```

Only `0` prints. The loop ends when `i` reaches 1.

[Complete example](../../examples/control-flow/condition_loops_and_loop_control.hlo)

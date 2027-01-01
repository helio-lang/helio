# `continue`

Skips the remainder of the nearest loop iteration.

```text
continue ";"
```

It is valid only inside a loop, has no label or value, and requires a
semicolon. A range loop advances its index, a condition loop reevaluates its
condition, and direct collection iteration advances to the next element.
Arenas crossed by the transfer are torn down.

```helio
import io;

@uses console
func main() {
    for i in 0..3 {
        if i == 1 { continue; }
        io.println(i);
    }
    for value in [10, 20, 30] {
        if value == 20 { continue; }
        io.println(value);
    }
}
```

This prints `0`, `2`, `10`, and `30`. Only the iteration for the skipped value
skips its print call.

[Complete example](../../examples/control-flow/condition_loops_and_loop_control.hlo)

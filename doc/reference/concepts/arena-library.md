# Arena library

`import arena;` exposes `arena.arena_new`, `arena.arena_destroy`, and
`arena.relocate`. There are no global aliases. The `arena name { ... }`
statement and `arena` parameter type remain language syntax and need no import.

```helio
import arena;
import array;
import io;
func main() {
    val owner = arena.arena_new();
    arena memory in owner {
        val values = array.alloc(memory, 2, 7);
        io.println(values[1]);
    }
    arena.arena_destroy(owner);
}
```

This prints `7`. Destruction consumes the owner; using it again is a
compile-time error. Ownership, exclusive borrowing, relocation, and escape
checks apply before C compilation, including calls through this namespace.
See [new](../builtins/arena-new.md), [destroy](../builtins/arena-destroy.md),
and [relocate](../builtins/relocate.md) for their precise contracts.

[Complete example](../../examples/memory/qualified-libraries.hlo).

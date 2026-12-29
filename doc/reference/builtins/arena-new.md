# `arena.arena_new`

`arena.arena_new() -> arena_owner` creates a fresh, empty arena. It takes no
arguments. Bind the result or pass it to a function that takes ownership.
Use [a scoped borrow](../types/arena-owner.md#access-and-lifetime) to allocate
in it. Allocation failure terminates the program.

See the [transfer example](../../examples/memory/arena-owner.hlo).

## Example

The `arena` block borrows `pool` to allocate two elements. It prints `7`. Once the block ends, the borrow is over and you can destroy the owner.

```helio
import arena;
import array;
import io;

func main() {
    val pool = arena.arena_new();
    arena work in pool {
        val values = array.alloc(work, 2, 7);
        io.println(values[0]);
    }
    arena.arena_destroy(pool);
}
```

# `in`

Separates a loop binding from a range or collection, or associates a scoped
function result with an arena parameter.

```text
for name in start ".." end Block
for name in collection Block
func name(..., memory: arena) -> owned[T] in memory Block
arena memory in pool Block
struct Dataset { pool: arena_owner, data: owned[int] in pool }
```

With `..`, `in` introduces a range-loop index and its two bounds. Without
`..`, the expression is a fixed array, `owned[T]` array, or `view[T]` and the
loop visits its elements directly; `in` does not test membership. See
[`for`](for.md). The return-type form names an arena parameter of the same
function; the checker verifies that the returned scoped value belongs to that
arena. See [arenas and lifetimes](../concepts/arenas-and-lifetimes.md) and the
[associated-return example](../../examples/memory/arena-associated-returns.hlo).

In an arena block, `in` introduces a [scoped borrow](../types/arena-owner.md).
In a [move-only struct](../types/structs.md#move-only-owner-structs), it
identifies the owner field responsible for a handle’s allocation.

## Example

The index takes the values `1` and `2`. The upper bound `3` is excluded.

```helio
import io;

@uses console
func main() {
    for i in 1..3 { io.println(i); }
    for value in [4, 5] { io.println(value); }
}
```

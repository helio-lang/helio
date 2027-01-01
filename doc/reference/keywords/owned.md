# `owned[T]`

The type of a move-only, arena-backed mutable handle. It is written only in a
type position and is allocated by `alloc` or buffer constructors. Binding,
assignment, return, and passing to another `owned[T]` parameter transfer
ownership; a moved source cannot be read. To read an owned array through a
`view[T]` parameter without moving it, create an explicit view with
`array.slice(owner)`; direct owned arguments to view parameters are rejected
with a diagnostic suggesting `array.slice(...)`. See
[ownership and moves](../concepts/ownership-and-moves.md) and
[full-view slices](../concepts/views.md#full-view-slices).

A mutable binding from `alloc` supports [typed array growth](../builtins/array-push.md).

A helper can return a [fresh collection](../concepts/arenas-and-lifetimes.md#returning-fresh-owned-collections)
without an arena argument. The caller receives the move-only handle.

## Example

Assignment transfers the handle to `current`. This prints `5`. Trying to read `original[0]` after the transfer is a compile-time error.

```helio
import array;
import io;

@uses console
func main() {
    val original: owned[int] = array.alloc(2, 5);
    val current = original;
    io.println(current[0]);
}
```

[Complete example](../../examples/memory/arena_allocation_and_owned_moves.hlo)

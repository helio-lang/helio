# Ownership and moves

An `owned[T]` handle has exactly one usable owner. Passing, assigning, binding,
or returning it transfers that ownership and leaves the old name moved. The
checker rejects any later read. Moving a handle does not free its arena-backed
storage; the arena still governs lifetime.

Reading an `owned[T]` array through a `view[T]` parameter requires an
explicit [`array.slice`](../builtins/slice.md) view, such as
`array.slice(owner)`. There is no automatic `owned[T]` to `view[T]` call
conversion: a direct owned argument to a `view[T]` parameter is rejected with
a diagnostic suggesting `array.slice(...)`. `owned[T]` parameters still move
their argument and buffers keep their explicit handle APIs. While a call
argument evaluates an explicit slice of an owner, a later argument of the same
call cannot move or mutate that owner; see
[full-view slices](views.md#full-view-slices).

[Move-only structs](../types/structs.md#move-only-owner-structs) keep the
owner and its associated handles together across function boundaries.

A separate [arena_owner](../types/arena-owner.md) transfers responsibility
for releasing the entire arena. Borrow it to allocate, then end the borrow
before passing it on or calling [arena_destroy](../builtins/arena-destroy.md).

## Example

Assignment transfers the handle to `current`. This prints `5`. Trying to read `original[0]` after the transfer is a compile-time error.

```helio
import array;
import io;

func main() {
    val original: owned[int] = array.alloc(2, 5);
    val current = original;
    io.println(current[0]);
}
```

[Complete example](../../examples/memory/arena_allocation_and_owned_moves.hlo)

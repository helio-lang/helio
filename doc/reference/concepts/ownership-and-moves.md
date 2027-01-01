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

Direct iteration over an `owned[T]` array is a read-only borrow, not a move:
`for value in values` leaves the owner usable after the loop. While the loop
runs, mutating, growing, shrinking, reassigning, or moving that named owner is
rejected with a borrow-conflict diagnostic. A direct slice in the collection
expression, such as `for value in array.slice(values)`, borrows `values` for
the loop body in the same way; a saved named view alias remains an independent
read-only window governed by the view rules. Multiple read-only iterations and
slices of the same owner are allowed. Element bindings are immutable; direct
iteration never moves an element out of the collection, and a collection with
a noncopyable element type is rejected. See [`for`](../keywords/for.md).

A separate [arena_owner](../types/arena-owner.md) transfers responsibility
for releasing the entire arena. Borrow it to allocate, then end the borrow
before passing it on or calling [arena.destroy](../builtins/arena-destroy.md).

An explicit [`io.Stream`](../types/io-stream.md) is also move-only:
`io.stream_close` consumes it, so use after close and double close are
compile-time moved-value errors. Stream handles cannot be stored in arrays,
structs, or tagged payloads. Inside a [`stream`](../keywords/stream.md) scope
the bound handle cannot be copied, moved, returned, or closed manually; the
compiler emits its one cleanup attempt on every permitted exit.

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

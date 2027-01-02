# Scoped handles

| Type | Construct using | Access and transfer |
| --- | --- | --- |
| `owned[T]` | [`array.alloc`](../builtins/alloc.md) | Grow with [array.push](../builtins/array-push.md) and shrink with [array.pop](../builtins/array-pop.md). Checked indexing, `.len`, and direct `for value in owner` iteration; writes through a `var` root; move-only. |
| `view[T]` | [`array.slice`](../builtins/slice.md) (`array.slice(source)` or a subrange) | Checked read-only indexing, `.len`, and direct `for value in view` iteration; copyable alias. |
| `owned[buffer]` | [`buffer.new`](../builtins/buffer-new.md), [`buffer.with_capacity`](../builtins/buffer-with-capacity.md) | Move-only growable byte buffer accessed through `buffer` builtins. |
| `map[K, V]` | [`map.new`](../builtins/map-new.md), [`map.new(memory)`](../builtins/map-new.md) | Move-only arena-backed typed map with insertion-order snapshots through the `map` library; see [maps](maps.md). |
| `set[K]` | [`set.new`](../builtins/set-new.md), [`set.new(memory)`](../builtins/set-new.md) | Move-only arena-backed typed set with insertion-order snapshots through the `set` library; see [sets](sets.md). |
| `arena` | Active lexical arena or forwarded capability parameter | Allocation access, without taking ownership of the arena. |
| `io.Stream` | [`stream`](../keywords/stream.md) scope or [`io.open_read`](../builtins/open-read.md) family | Move-only typed file handle; not arena-backed. Scoped handles cannot be copied, moved, or manually closed. |

The element type `T` must be a non-scoped value type other than `void` and
cannot be `io.Stream`. Direct iteration accepts `owned[T]` and `view[T]`
collections, borrows a named collection read-only for the loop (including the
named owned source of a direct `array.slice(...)` collection expression),
binds each element immutably, and rejects conflicting mutation or moves during
the loop; see [`for`](../keywords/for.md).
The storage length is determined at runtime, unlike a fixed-size array.
The checker prevents a value from escaping its arena and rejects reads after
a move. Copying a view does not copy the backing elements. Create a view
explicitly with [`array.slice`](../builtins/slice.md): the one-argument form
covers a whole owned array or view without moving it, and the three-argument
form selects a subrange. There is no automatic `owned[T]` to `view[T]` call
conversion; a direct owned argument to a `view[T]` parameter is rejected with
a diagnostic suggesting `array.slice(...)`, including generic and explicit
type-argument calls. Buffers are not converted. See
[ownership and moves](../concepts/ownership-and-moves.md) and
[views](../concepts/views.md#full-view-slices).

The `arena` parameter type provides access to a caller's arena without
transferring its lifetime. A function can return scoped storage through
an explicit `in arena_parameter` contract. See
[arenas and lifetimes](../concepts/arenas-and-lifetimes.md) for details.

[Owner structs](structs.md#move-only-owner-structs) can transfer an associated
array, view or buffer together with its arena.

## Automatic local storage

`array.alloc(count, initial)`, `buffer.new()` and `buffer.with_capacity(capacity)`
use a private arena shared with temporary text at the same lifetime.
An explicit arena block does not change this choice. Automatic arrays can
contain strings, including those nested in copyable values. Overwriting or
popping an element can leave its bytes allocated until the arena exits.

An allocation used only in one loop iteration is reclaimed when that
iteration ends, including a false condition, a jump or an early return.
Range bounds run once in the enclosing scope. Saving an owner or slice
in an outer binding keeps the allocation in the enclosing iteration or
function that covers that binding. All possible sources count at a branch
or across repeated assignments. Replacements can accumulate until that
scope exits. A buffer snapshot has a separate string lifetime. See
[iteration collections](../../examples/memory/iteration-collections.hlo).

Moving the handle or taking a slice preserves its storage lifetime.
A function can return a [fresh owned result](../concepts/arenas-and-lifetimes.md#returning-fresh-owned-collections)
in caller storage. Automatic views cannot be returned. The private arena
cannot be named, borrowed or relocated. It cannot satisfy an explicit
arena association for a parameter, return or owner field.
See [local collections](../../examples/memory/local-collections.hlo).

## Examples

- [Arena allocation and owned moves](../../examples/memory/arena_allocation_and_owned_moves.hlo)
- [Read-only views and subslices](../../examples/memory/read_only_views_and_subslices.hlo)
- [Reusable buffers](../../examples/memory/reusable_buffers.hlo)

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

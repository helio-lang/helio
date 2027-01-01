# Array library

`import array;` exposes `array.alloc`, `array.slice`, `array.push`,
`array.pop`, and `array.capacity`. There are no global aliases.
Fixed array literals, indexing, `.len`, direct `for value in collection`
iteration, and `owned[T]`/`view[T]` remain language syntax and need no import.

```helio
import array;
import io;
@uses console
func main() {
    var values = array.alloc(0, 0);
    array.push(values, 7);
    val first = array.slice(values, 0, 1);
    io.println(first[0]);
}
```

This prints `7`. Allocation may use automatic storage or an explicit arena.
`array.slice(source)` creates a full-length read-only view without moving the
owner or copying elements, and evaluates `source` once; the three-argument form
selects a subrange. Passing an owned array directly to a `view[T]` parameter
is rejected with a diagnostic suggesting `array.slice(...)`; see
[full-view slices](views.md#full-view-slices). Owned arrays also accept
parenthesis-free zero-argument receiver calls: `values.capacity` (or
`values.capacity()`) for `array.capacity`, and `values.pop` (or
`values.pop()`) for a mutable `array.pop`. Receiver calls do not require
`import array;`; see [receiver calls](functions-and-calls.md#receiver-calls).
Owned array fills, pushes and element writes copy active text bytes into the
array's backing arena. The compiler infers element types and enforces moves,
mutation, bounds, and view lifetimes. These polymorphic intrinsics use empty native registry
signatures in `stdlib/array.hlo`; those declarations are not their call
signatures. See [allocation](../builtins/alloc.md), [slicing](../builtins/slice.md),
[push](../builtins/array-push.md), [pop](../builtins/array-pop.md), and
[capacity](../builtins/array-capacity.md) for the call contracts.

[Complete example](../../examples/memory/qualified-libraries.hlo).

# `for`

Repeats a block while a condition holds, over a half-open integer range, or
over the elements of a collection.

```text
for Expr Block
for name in Expr ".." Expr Block
for name in Expr Block
```

The condition form requires `bool` and evaluates before each iteration. The
range form requires `int` bounds, evaluates them once left-to-right, and binds
an immutable `int` index for the body. Its start is included and its end is
excluded; an empty or backwards range runs zero times.

The collection form accepts a fixed-size array, an `owned[T]` array, or a
`view[T]`. It evaluates the collection expression exactly once, before the
first iteration, then visits each element in index order; an empty collection
runs zero times. The loop name is an immutable copy of the current element,
scoped to the loop body, and does not change the collection. Use an explicit
indexed loop when the index is needed. Arrays and views cannot contain buffer
handles, and the checker rejects other collection types before C generation.

Direct iteration borrows a named array read-only for the loop body. An
`owned[T]` collection is not moved and remains usable after the loop, and
mutating, growing, shrinking, or moving the iterated fixed or owned array while
the loop runs is rejected. A direct slice in the collection position, such as
`for value in array.slice(owner)`, also borrows its named owned source for the
loop body, so mutating or moving that owner inside the loop is rejected.
Multiple read-only iterations or slices of the same collection are allowed. A
named view alias is already a read-only window; writes through a separate
writable owner remain governed by the view rules and do not invalidate a saved
view. Iteration never moves an element out of a collection. Current array
element types are copyable values, so each immutable binding receives a copy;
a collection with a noncopyable element type is rejected instead of copied or
moved.

All three forms require a block. Loops do not prove a non-void function
returns. Temporary text used only by one iteration follows the
[iteration storage rules](../concepts/string-interpolation.md#iteration-storage).

```helio
import array;
import io;

@uses console
func main() {
    val fixed = [10, 20, 30];
    for value in fixed { io.println(value); }

    var values = array.alloc(3, 7);
    values[1] = 9;
    val seen = array.slice(values);
    var total = 0;
    for value in seen { total += value; }
    io.println(total);

    for i in 0..2 { io.println(i); }
    for true { break; }
}
```

This prints `10`, `20`, `30`, `23`, `0`, and `1`.

Use [`break`](break.md) or [`continue`](continue.md) for loop control. See the
[direct iteration example](../../examples/control-flow/direct_array_iteration.hlo),
the [range-loop example](../../examples/control-flow/half_open_range_loops.hlo),
and the [condition-loop example](../../examples/control-flow/condition_loops_and_loop_control.hlo).

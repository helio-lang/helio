# `array.array_pop`

`array.array_pop(array) -> T`

`value.pop` and `value.pop()` are equivalent mutating receiver calls; they
require a mutable array receiver and do not require `import array;`; see
[receiver calls](../concepts/functions-and-calls.md#receiver-calls).

Pass one positional argument naming a live `var` of type `owned[T]` from
[alloc](alloc.md). A view, fixed array, byte buffer, temporary or immutable
binding is a compile-time error. The operation borrows the owner, returns
the last element by value and decreases `.len` by one. Copying any active strings takes time proportional to their total byte length.
Popping an empty array traps at the call. Check `.len > 0` first.

Capacity and existing slices are unchanged. The next
[push](array-push.md) reuses the vacated slot, which can be visible to
an existing slice. [Runnable example](../../examples/memory/growable_arrays.hlo).

## Example

The first push grows an empty array. Popping removes `42` but retains the slot for reuse. This prints `42`, `0` and `1` on separate lines.

```helio
import array;
import io;

func main() {
    var values = array.alloc(0, 0);
    array.array_push(values, 42);
    io.println(array.array_pop(values));
    io.println(values.len);
    io.println(array.array_capacity(values));
}
```

# `array.array_capacity`

`array.array_capacity(array) -> int`

`value.capacity` and `value.capacity()` are equivalent receiver calls and do
not require `import array;`; see [receiver calls](../concepts/functions-and-calls.md#receiver-calls).

Pass one positional `owned[T]` expression. The call reads the number of
allocated element slots in constant time without moving the owner. Both
`val` and `var` work. Views, byte buffers and fixed arrays are type errors.

Capacity starts at the count passed to [alloc](alloc.md), increases on
[push](array-push.md) when full and stays unchanged on [pop](array-pop.md).
Only indices in `0..array.len` are accessible, even when capacity is larger.

[Runnable example](../../examples/memory/growable_arrays.hlo).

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

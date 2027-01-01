# `math.to_int`

`math.to_int(value: float) -> int`

`value.to_int` and `value.to_int()` are equivalent receiver calls on a `float`
and do not require `import math;`; see
[receiver calls](../concepts/functions-and-calls.md#receiver-calls).

Converts a finite `float` to `int` by discarding its fractional part (rounding
toward zero). It traps with `numeric conversion out of range` for non-finite
values or values outside the signed 64-bit `int` range. There is no implicit
numeric conversion.

```helio
import math;
import io;

@uses console
func main() {
    io.println(math.to_int(-3.9));
}
```

This prints `-3`.

To convert text such as `"42"`, use [parse_int](parse-int.md) and handle the possible `none`.

[Complete example](../../examples/basics/numeric_conversions_and_bitwise.hlo)

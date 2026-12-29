# `math.to_float`

`math.to_float(value: int) -> float`

Converts an `int` to the C99 `double` used by Helio's `float` type. Very large
integers may be rounded because `double` has finite precision. There is no
implicit numeric conversion.

```helio
import math;
import io;

func main() {
    io.println(math.to_float(7) / 2.0);
}
```

This prints `3.5`.

To convert text such as `"3.5"`, use [parse_float](parse-float.md) and handle the possible `none`.

[Complete example](../../examples/basics/numeric_conversions_and_bitwise.hlo)

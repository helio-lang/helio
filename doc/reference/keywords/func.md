# `func`

Declares a top-level function.

```text
[Annotation] func name ["[" TypeParam {"," TypeParam} "]"] "(" [Param {"," Param} [","]] ")" ["->" (Type | ReturnShape) ["in" arena]] Block
Annotation = "@uses" Effect {"," Effect} | "@provides" Effect {"," Effect}
Param = name ":" Type ["=" constant Expr]
ReturnShape = "(" ReturnPart "," ReturnPart {"," ReturnPart} ")"
```

Parameters are immutable and typed. The default result is `void`; a non-void
function must return a matching expression on every path that reaches its end.
The final expression of its block is an implicit return for a scalar result.
A [multiple return shape](../concepts/tuple-assignment.md) requires an explicit
return; its `string` leaves use caller-supplied result storage. Calls may be
recursive or refer to later declarations. `main` takes no parameters and
returns `void` or `int`.

```helio
import io;

func add(a: int, b: int = 1) -> int { a + b; }

@uses console
func main() {
    io.println(add(4, b: 2));
}
```

Function effect annotations are optional; an unannotated function is pure.
Calling an effectful operation requires the caller to declare a covering
[effect contract](../concepts/effect-contracts.md) with
[`@uses`](uses.md), while [`@provides`](provides.md) is reserved for bundled
library sources. See [functions and calls](../concepts/functions-and-calls.md).
Inferred type parameters on functions follow the
[generic function rules](../concepts/functions-and-calls.md#generic-functions).

Parameters of type `arena` permit allocation into caller-owned storage.
An `owned[T]` or `owned[buffer]` result without `in` must be
[fresh](../concepts/arenas-and-lifetimes.md#returning-fresh-owned-collections).
Other scoped results require an explicit `in arena_parameter` clause.
An `owned[T]` array argument is not converted automatically for a `view[T]`
parameter; pass an explicit `array.slice(...)` view with the required
lifetime, or use an `owned[T]` parameter to move the handle. While an explicit
slice argument borrows an owner, later arguments of the same call cannot move
or mutate it. See
[full-view slices](../concepts/views.md#full-view-slices).

The named argument overrides the default, so this prints `6`. Omitting it would print `5`.

[Complete example](../../examples/functions/named_and_default_arguments.hlo)

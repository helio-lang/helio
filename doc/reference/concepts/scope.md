# Scope

Names live from their declaration to the end of their lexical block. Nested
blocks may shadow an outer name but one scope cannot declare it twice. Function
parameters, `if` branches, loop bodies, match arms, arenas, and
[`stream`](../keywords/stream.md) blocks establish the relevant scopes.
Arena-backed values additionally obey lifetime-depth rules, and a scoped
stream binding is visible only inside its block and closes on every exit.

## Example

Inside the branch the new `name` hides the outer one. The two lines print `inner` then `outer`.

```helio
import io;

@uses console
func main() {
    val name = "outer";
    if true {
        val name = "inner";
        io.println(name);
    }
    io.println(name);
}
```

[Complete example](../../examples/basics/primitive_values_and_scopes.hlo)

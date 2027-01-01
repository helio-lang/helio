# `@uses`

`@uses` declares the effects an ordinary function may exercise. It is written
before a function declaration, before any `pub` or `native` modifier.

```text
["@uses" EffectName {"," EffectName}] ["pub"] "func" ...
```

Effect names are comma-separated built-in identifiers: `console`, `filesystem`,
`process`, and `clock`. Order does not matter, duplicate or unknown names are
compile-time errors, and an unannotated function declares no effects. Declaring
an effect the function does not actually exercise is allowed.

The declared set is an upper bound. Every call in the function body must require
only effects in the caller's effective contract, including effects reached
through helper functions and recursive calls. `main` follows the same rule.
`@uses` is valid on ordinary functions but rejected on `native` declarations;
native effects use [`@provides`](provides.md).

```helio
import io;

@uses console
func show(value: int) {
    io.println("value: $value");
}

@uses console
func main() {
    show(7);
}
```

This prints `value: 7`. Removing either annotation is a compile-time effect
error at the call that needs `console`. See the full
[function effect contract](../concepts/effect-contracts.md), including
multi-effect calls, generics, implicit stream cleanup, and diagnostics.

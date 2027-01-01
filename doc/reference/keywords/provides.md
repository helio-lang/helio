# `@provides`

`@provides` marks a function or native declaration as a source of one or more
effects. It is reserved for the Helio runtime and bundled standard library.

```text
["@provides" EffectName {"," EffectName}] ["pub"] ["native"] "func" ...
```

Provided effects are part of the function's public contract and flow to every
caller exactly like `@uses` effects. A caller must cover them; a source
annotation cannot hide effects exercised by the function body. An ordinary
bundled standard-library wrapper may combine `@provides` and `@uses`: its body
is checked against their union, and callers see the union.

Only compiler-resolved trusted library identity can use `@provides`. User
sources, imported user modules, relative paths, and lookalike local directories
are rejected with `effect providers are restricted to bundled standard library
sources`. Bundled libraries must be imported by their canonical module name.
Native declarations use `@provides` and no `@uses`, and the declared effects
must match the runtime binding contract.

```helio
// Declaration form in bundled stdlib/io.hlo; user modules cannot copy this.
@provides console
pub native func println(value: any);
```

See [`@uses`](uses.md), the [effect contract rules](../concepts/effect-contracts.md),
and [native declarations](native.md).

# `native`

`native` is a contextual form for declarations in the bundled `arena`, `array`, `buffer`, `text`, `hash`, `io`, and
`process` standard-library sources. It declares a public function supplied by
the compiler runtime, with a signature but no Helio body:

```helio
@provides process
pub native func arg_count() -> int;
```

The declaration above appears in [`stdlib/process.hlo`](../../../stdlib/process.hlo).
Ordinary program and local-module sources cannot use `native`; the compiler
reports `native declarations are restricted to bundled libraries`. A native
declaration must use `pub`, end in `;`, and match an installed intrinsic's name,
parameter types, arity, result, and effect contract. Effectful native
declarations use [`@provides`](provides.md); `@uses` on a native declaration is
rejected. The compiler rejects signature or effect mismatches before C
compilation. Callers use `import process;` and `process.arg_count()` and must
cover the provided `process` effect in their own
[effect contract](../concepts/effect-contracts.md).

In [`stdlib/io.hlo`](../../../stdlib/io.hlo), `any` is allowed only as the
printing parameter type. It denotes the existing print rule: one `int`,
`float`, `bool`, or `string`. It is not a general dynamic type. See the
[I/O library](../concepts/io-library.md) and [process library](../concepts/process-library.md).

[Complete caller example](../../examples/io/command_line_arguments.hlo)

Array operations, relocation, and `hash.key` use empty native registry signatures
because their call types depend on arguments. Their public call contracts live in
the individual reference pages. Buffer constructors retain intrinsic
automatic-storage overloads and result lifetimes. These bindings do not weaken
ownership or escape checks.

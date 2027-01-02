# Function effect contracts

Helio makes external effects part of a function's declared contract. A
function's annotations describe which host capabilities it may use; calls are
checked at compile time before any C is generated.

```helio
import io;

func greeting(name: string) -> string {
    "Hello, $name!";
}

@uses console
func say_hello(name: string) {
    io.println(greeting(name));
}

@uses console
func main() {
    say_hello("Helio");
}
```

Printing `Hello, Helio!` is the only output. `greeting` is pure; `say_hello`
and `main` declare `console` because their bodies call `io.println` or a
function that does.

## Syntax and placement

Annotations appear immediately before a function declaration, before the
contextual `pub` and `native` modifiers.

```text
@uses EffectName {"," EffectName}
@provides EffectName {"," EffectName}
["@uses ..."] ["@provides ..."] ["pub"] ["native"] "func" ...
```

At most one `@uses` and one `@provides` annotation may appear on a declaration.
Effect names are comma-separated identifiers; order does not matter. Duplicate
effect names, duplicate annotations, unknown effect names, and annotations on
structs or enums are compile-time errors. An annotation may not be placed on a
local binding or expression.

## Effect catalog

Effect names are built-in language identifiers, not module names or exports.
They are independent of the module that provides the operation.

| Effect | Meaning | Current sources |
| --- | --- | --- |
| `console` | Read standard input or write standard output or standard error. | `io.print`, `io.println`, `io.eprint`, `io.eprintln`, `io.read_line` |
| `filesystem` | Open, read, write, close, rename, remove, create, list, inspect, or query metadata for files and directories. | Whole-file, metadata, query, directory, and streaming `io` operations and a `stream` scope's implicit open and close |
| `process` | Access process arguments, environment, child process launch, or exit status. | `process.arg_count`, `process.arg_at`, `process.exit_code`, `process.env`, `process.run`, and the compiler's host process services |
| `clock` | Read the host clock or elapsed time. | The compiler runtime's internal time binding; public time APIs are pending S4 |

Other catalog candidates (`network`, `random`, `threads`, and `async`) are not
accepted effect names until their runtime or library capabilities exist.
Requesting an unknown name is a compile-time error rather than a silent typo.

Bundled modules `math`, `path`, `text`, `hash`, `arena`, `array`, and `buffer` are pure:
importing them or calling their operations requires no effect annotation.

## Contract rules

- An unannotated ordinary function has the empty effect set. `@uses e1, e2`
  declares an upper bound on the effects its body may exercise. Declaring an
  effect that is never exercised is allowed.
- A function's effective contract is the union of its `@uses` and `@provides`
  effects. A call is valid only when every effect in the callee's contract is
  also in the caller's effective contract. Missing effects are checked
  transitively across helper calls, local module imports, and recursive calls.
  A caller must cover all declared effects even when a branch is never taken.
- `@provides` marks a source of an effect and includes that effect in the
  function's contract for every caller. Only the Helio runtime and bundled
  standard library may use `@provides`; an `@uses` annotation cannot remove or
  hide an effect supplied by `@provides`.
- Trust comes from compiler-resolved library identity. A user source file,
  imported user module, relative path, locally named `stdlib` directory, or
  symlink to a bundled file cannot define a provider. Bundled libraries must be
  imported by their canonical module name (`import io;`), not by relative path.
- A bundled standard-library wrapper may combine `@provides` and `@uses` to
  declare both the effect it introduces and effects it calls. Its body is
  checked against the union, so it cannot omit an effect it actually exercises.
- Native declarations have no Helio body and use `@provides` only. Their
  declared effects must match the runtime binding's effect contract; `@uses` on
  a native declaration is rejected. A wrong or missing annotation on a bundled
  native declaration is a compile-time error.
- Entry points follow the same rules, including `main`. `main` needs `@uses`
  for the effects it exercises and for effects of functions it calls.
- Imports alone have no effect. A `stream read`, `stream write`, or `stream
  append` scope performs an implicit filesystem open and close, so the enclosing
  function must declare `filesystem` even if it calls no file function
  explicitly.
- Default parameter expressions are constant expressions and cannot call
  functions, so they introduce no effects. Generic function templates carry
  their effect contracts into every concrete specialization. First-class
  callable values do not exist yet; when they are added, their contracts must
  participate in the same subset check.
- Enforcement is compile-time only. No runtime checks, capability objects,
  handlers, or dynamic effect dispatch are emitted. Existing ownership,
  lifetime, bounds, arithmetic, and trap behavior is unchanged.

## Diagnostics

A missing effect is reported at the call site with the callee, the undeclared
effect or effects, and a suggested annotation change. For example, omitting
`@uses console` on `main` produces:

```text
example.hlo:2:18: error: call to 'io.println' uses undeclared effect 'console'; add '@uses console' to 'main'
func main() { io.println(1); }
                 ^^^^^^^
```

When the caller already has an `@uses` annotation, the suggestion shows the
extended set. A missing implicit stream effect is reported at the stream scope.
An unknown or duplicate effect name is reported at that name, and a user
`@provides` declaration is reported at the annotation with `effect providers
are restricted to bundled standard library sources`.

## Limitations

A contract is a static description of possible native behavior, not a proof of
referential transparency or a sandbox. Compiler-trusted runtime bindings and
bundled standard-library implementations are validated against the intrinsic
catalog, but arbitrary behavior in native C code remains the runtime author's
responsibility. Services, dependency injection, effect handlers, and
user-defined effect providers are outside the current contract. See the
[runtime and bootstrap internals](../../internals/standard-library.md) for the
trusted binding boundary.

See [`@uses`](../keywords/uses.md), [`@provides`](../keywords/provides.md),
[`stream`](../keywords/stream.md), the [I/O library](io-library.md), the
[process library](process-library.md), and the
[effectful greeting example](../../examples/basics/hello_world.hlo).

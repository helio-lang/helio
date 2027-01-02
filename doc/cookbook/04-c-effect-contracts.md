# 04C · Function effect contracts

External I/O changes the world outside your program. Helio lets a function
signature state which external capabilities it may use, and checks that callers
declare at least those capabilities. This makes I/O visible before the program
runs and lets the compiler catch a helper that quietly starts reading files or
printing.

The full rules live in the
[function effect contract reference](../reference/concepts/effect-contracts.md).

## Declare an effect with `@uses`

The compiler already knows which standard-library operations have effects:
`io.println` needs `console`, file, metadata, filesystem-query, and directory
operations need `filesystem`, and process queries or child launches need
`process`. An ordinary function
starts with no effects. Add `@uses` immediately before `func` to declare the
effects its body may use.

```helio
import io;

@uses console
func main() {
    io.println("effect checked");
}
```

```text
effect checked
```

If you forget the annotation, compilation stops before C generation with a
diagnostic at the call that needs the effect:

```text
example.hlo:3:18: error: call to 'io.println' uses undeclared effect 'console'; add '@uses console' to 'main'
func main() { io.println("x"); }
                 ^^^^^^^
```

Several effects are written in one comma-separated list, such as
`@uses console, filesystem`. Order does not matter, and declaring an effect you
do not actually use is allowed. Duplicate or unknown effect names are errors.
The currently accepted effect names are `console`, `filesystem`, `process`,
and `clock`; `clock` describes host time reads used by the runtime while public
time APIs are still planned.

## Propagate effects through wrappers, recursion, and generics

A call is valid only when the callee's effects fit inside the caller's declared
effects. That rule applies transitively through helper calls, wrappers,
imported modules, recursive calls, and generic specializations. A pure helper
needs no annotation; a wrapper that prints needs `console`, and its caller needs
`console` too.

```helio
import io;

func label(value: int) -> string {
    "value=$value";
}

@uses console
func show(value: int) {
    io.println(label(value));
}

@uses console
func announce[T](item: T) -> T {
    io.println("item");
    item;
}

@uses console
func main() {
    show(2);
    io.println(announce("x"));
}
```

```text
value=2
item
x
```

Notice that `label` is pure, `show` declares the console effect it uses, and
`main` covers both calls. `announce` is generic; every concrete specialization
inherits the template's contract. Default parameter expressions remain
constant expressions, so they cannot call effectful functions. Imports alone
have no effect: importing `math`, `path`, `text`, `hash`, or `map` and calling their pure
operations needs no annotation.

## Combine effects and respect implicit cleanup

Some programs need more than one capability. The recipe below both prints and
reads process arguments, so it declares two effects.

```helio
import io;
import process;

@uses console, process
func main() {
    io.println("args: ${process.arg_count()}");
}
```

```text
args: 0
```

A `stream read`, `stream write`, or `stream append` scope automatically opens
and closes a file. You do not write an `io.open_*` call, but the implicit
operation is still a filesystem effect: every function containing the scope,
and every caller of that function, must cover `filesystem`. The next example
also prints a result, so it declares both effects.

```helio
import io;

@uses filesystem
func count_lines(path: string) -> result[int, io.IoError] {
    var count = 0;
    stream read path as input {
        for true {
            match io.stream_read_line(input)? {
                some(line) { count += 1; }
                none { break; }
            }
        }
    }?;
    ok(count);
}

@uses console, filesystem
func main() -> int {
    match count_lines("doc/examples/basics/hello_world.hlo") {
        ok(count) { io.println(count > 0); }
        err(error) { io.println("could not read file"); }
    }
    0;
}
```

```text
true
```

## Understand `@provides` and trusted providers

`@provides` marks an operation as a source of an effect. It is reserved for the
Helio runtime and bundled standard library; writing `@provides` in a program or
local module is a compile-time error with `effect providers are restricted to
bundled standard library sources`. A user annotation cannot hide an effect or
invent a trusted provider by naming a local file `io.hlo` or placing it under a
local `stdlib` directory. Bundled libraries must be imported by their canonical
module name.

The standard library declares its native operations with `@provides`, for
example `@provides console` on `io.println`. The compiler validates those
declarations against its runtime binding contracts. A bundled standard-library
wrapper with a Helio body may combine `@provides` and `@uses`; its own body is
checked against the union of both sets, and callers must cover that union.
Entry points such as `main` obey the same rules as every other function.

Contracts are checked only at compile time. They do not add runtime checks,
capability objects, or effect handlers, and they do not prove that trusted
native code is pure. They make dependencies visible and catch missing
declarations or accidental new effects early.

## Practice

1. Add `@uses console` to a printing function and check that removing it from
   `main` changes the diagnostic to point at the wrapper call.
2. Write a helper that both calls `io.println` and reads a file; declare
   `@uses console, filesystem` and observe that a caller declaring only
   `console` is told to add `filesystem`.
3. Move a printing helper into a local module. Keep its `@uses console`
   annotation, annotate the caller, then remove one annotation and read the
   compiler's suggested fix.

See [`@uses`](../reference/keywords/uses.md),
[`@provides`](../reference/keywords/provides.md),
[stream](../reference/keywords/stream.md), and the
[I/O library](../reference/concepts/io-library.md).

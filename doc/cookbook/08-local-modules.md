# 08 · Local modules

Local modules share source without a package manager, runtime linker, or
initialization system. Compilation still produces one C99 translation unit and
one native executable.

When a program becomes larger, split it into files with a clear responsibility:
one for the entry point, another for reusable calculations or data types. An
import makes another file's public declarations accessible through a namespace
(the module's name), without copying and pasting its code.

## A small module

Declarations are private by default. Export the intentional API with `pub`.

```
// math_utils.hlo
pub func gcd(a: int, b: int) -> int {
    var left = a;
    var right = b;
    for right != 0 { val next = left % right; left = right; right = next; }
    left;
}
```

Import a relative path and use the basename without `.hlo` as its namespace:

```
import io;

import "./math_utils.hlo";

@uses console
func main() {
    io.println(math_utils.gcd(12, 18));
}
```

Run the complete pair with `./helio run doc/examples/modules/main.hlo`.
A public function's effect contract is part of its exported API: annotate
effectful helpers with `@uses` and cover them at the call site. Imports alone
have no effect, and local modules cannot declare `@provides`; see
[function effect contracts](04-c-effect-contracts.md).

## Public structs

`pub struct` exports both a type and its ordinary named-field constructor.
The complete pair in the repository uses a `Result` struct as well as `gcd`.
To recreate it yourself, make a directory containing these two files:

```
// math_utils.hlo
pub func gcd(a: int, b: int) -> int {
    var left = a;
    var right = b;
    for right != 0 { val next = left % right; left = right; right = next; }
    left;
}

pub struct Result { value: int }
```

```
import io;

// main.hlo
import "./math_utils.hlo";

@uses console
func main() {
    io.println(math_utils.gcd(12, 18));
    val result = math_utils.Result { value: 42 };
    io.println(result.value);
}
```

Run the repository's equivalent pair and observe its output:

```sh
./helio run doc/examples/modules/main.hlo
```

```text
6
42
```

`math_utils.gcd` is the exported function in `math_utils.hlo`, and
`math_utils.Result` is the exported type. Once a struct value is constructed,
its fields work as usual. `pub` exposes a declaration to importing source
files, not to arbitrary foreign libraries. If you remove `pub` from `gcd`,
calls inside its file still work, but the imported call fails at compile time.

Try putting a private helper in `math_utils.hlo` and invoking it from a public
function there. This allows you to change the internal calculation without
making the helper part of the module's public interface.

### Export a generic value type

The same `pub` rule applies to a generic struct. Put these two files together:

```
// generic_box.hlo
pub struct Box[T] { value: T; }
pub func lift[T](value: T) -> Box[T] { Box[T] { value: value }; }
```

```
import io;

// generic_main.hlo
import "./generic_box.hlo";

@uses console
func main() {
    val number = generic_box.Box[int] { value: 5 };
    io.println(number.value);
    io.println(generic_box.lift("hi").value);
}
```

Run the [repository pair](../examples/modules/generic_main.hlo) with
`./helio run doc/examples/modules/generic_main.hlo`. It prints:

```text
5
hi
```

The qualified type `generic_box.Box[int]` supplies an explicit type argument.
The `lift` call infers its function type argument from `"hi"`. Removing `pub`
from the struct makes the constructor private, even if a public function in
the same module returns one. The [generic struct reference](../reference/types/structs.md#generic-value-structs)
defines the type and visibility rules.

## Explore a multi-file application

The [expense project](09-expense-tracker.md) uses `main.hlo` for file
processing and `amounts.hlo` for validation. The module exports
`parse_amount` and keeps `in_range` private. The public function can call
the private helper in its own file.

To practice visibility, copy both project files into a temporary directory.
Add a call to `amounts.in_range(5)` in the copied entry point and run
`./helio emit-c` on that copy from the repository root. The compiler
reports that the member is private. Restore the call to the public API.
Imports resolve relative to the file containing the import. Move the copied
entry point into a subdirectory and update its import to
`../amounts.hlo`. Build it again to check the path.

## Choose and import a standard library

Helio bundles its standard library with the compiler. Put an import before
your declarations, then prefix calls with the module name and a dot. For
example, `import path;` makes `path.join("data", "sales.txt")` available.
Bundled imports work from any source directory and need no file path.
Import each module you use in the source file that calls it.

| Import | Use it for | Example calls |
| --- | --- | --- |
| `import io;` | Print to standard streams, read input and files, inspect metadata, or manage directories | `io.println("Hello")`, `io.read_line()`, `io.metadata("data")` |
| `import process;` | Read command-line arguments or environment variables, set exit status, or run a child process | `process.arg_count()`, `process.arg_at(0)`, `process.env("HOME")`, `process.run` |
| `import path;` | Join paths and inspect their components without opening files | `path.join("data", "sales.txt")`, `path.extension("sales.txt")` |
| `import math;` | Calculate with numeric helpers and conversions | `math.gcd(12, 18)`, `math.to_float(3)` |
| `import text;` | Inspect string bytes, slice text and parse numbers when using qualified calls | `text.byte("abc", 0)`, `text.parse_int("42")` |
| `import array;` | Allocate and work with growable typed arrays | `array.push`, `array.capacity` |
| `import buffer;` | Build text incrementally in a growable byte buffer | `buffer.new`, `buffer.append` |
| `import hash;` | Hash supported map key types deterministically | `hash.key(42)` |
| `import map;` | Create typed maps, update and query entries, and take ordered key/value snapshots | `map.new()`, `map.set`, `map.get`, `map.keys` |
| `import set;` | Create typed sets, add and test members, and take ordered snapshots | `set.new()`, `set.add`, `set.contains`, `set.items` |
| `import arena;` | Create, release or relocate explicitly managed arena storage | `arena.new()`, `arena.destroy` |

For example, this program imports two modules and uses each name to identify
where a function comes from.

```helio
import io;
import math;

@uses console
func main() {
    io.println(math.gcd(12, 18));
}
```
```text
6
```

For storage and ownership examples, see [collections](05-arenas-and-ownership.md),
[buffers](05-c-buffers.md) and [advanced arenas](05-d-advanced-arenas.md).
For text parsing, see [I/O and text parsing](04-b-io.md). A call such as
`println(6)` needs the `io.` prefix even after importing `io`. Built-in text
receiver calls such as `"abc".byte(0)` and `"abc".slice(0, 2)` are language
syntax and do not need `import text;`; see [text receivers](04-b-io.md#call-text-receivers-with-explicit-arguments).
Qualified calls through an imported local module basename still win over a
built-in receiver name, so `byte_tools.byte(1)` calls the module export.

## Bundled native declarations

The bundled `arena`, `array`, `buffer`, `text`, `hash`, `map`, `set`, `io`, and `process` modules
list their native functions in the corresponding `stdlib/*.hlo` files. A declaration such as
`pub native func arg_count() -> int;` names a runtime function and states its
signature. The compiler verifies that signature before compiling callers.
This form is reserved for the bundled sources; ordinary local modules use
`pub func` with a Helio body. See the [native reference](../reference/keywords/native.md).

## Resolution and limits

- Imports precede declarations. Bundled libraries use their names as prefixes:
  `math.sqrt(4.0)`, `path.join("a", "b")`, `io.println("Hello")`, and
  `process.arg_count()` work from any directory; `process.env` reads one
  inherited environment variable, and `process.run` is also available after
  `import process;` for child programs with inherited streams and recoverable
  launch errors.
  The `arena`, `array`, `buffer`, `text`, `hash`, `map`, and `set` libraries use the same rule. Unqualified library calls are rejected. `hash.key` hashes supported keys for the map/set contract, `import map;` provides typed maps, and `import set;` provides typed sets; see [hash supported keys consistently](03-functions-and-data.md#hash-supported-keys-consistently), [store keyed values in a typed map](03-functions-and-data.md#store-keyed-values-in-a-typed-map), and [store unique values in a typed set](03-functions-and-data.md#store-unique-values-in-a-typed-set).
- Local paths start with `./` or `../`, end in `.hlo`, and resolve from the
  importing file. Their basenames must be Helio identifiers and become module
  names.
- A module is parsed and checked once. Duplicate imports/basenames and cycles
  are errors, as are unknown modules/exports and private-member access.
- Only the root source file can define `main`; imported declarations are never
  injected into the unqualified scope.
- Imported C function symbols include the module basename, preventing C name
  collisions. Diagnostics retain the path and span of the relevant source.

There are intentionally no aliases, package search paths, selective imports,
cyclic interfaces, module variables, or dynamic loading. There is no official
package manager: local imports are paths to source files, not automatically
downloaded dependencies. Bundled modules use `import math;`, `import path;`, `import hash;`, `import map;`, `import set;`, `import io;`, or `import process;`.
See the [module reference](../reference/concepts/modules.md) for exact rules.

## Practice

- Create a local module exporting a `double` function and call it from `main`.
- Add a public struct and construct it in the importing file.
- Remove `pub` from a declaration to see the visibility diagnostic.
- Put the module in a subdirectory and update the relative import path.

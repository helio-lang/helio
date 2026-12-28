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

func main() {
    io.println(math_utils.gcd(12, 18));
}
```

Run the complete pair with `./helio run doc/examples/modules/main.hlo`.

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

## Bundled native declarations

The bundled `io` and `process` modules list their callable functions in
`stdlib/io.hlo` and `stdlib/process.hlo`. A declaration such as
`pub native func arg_count() -> int;` names a runtime function and states its
signature. The compiler verifies that signature before compiling callers.
This form is reserved for the bundled sources; ordinary local modules use
`pub func` with a Helio body. See the [native reference](../reference/keywords/native.md).

## Resolution and limits

- Imports precede declarations. Bundled libraries use their names as prefixes:
  `math.sqrt(4.0)`, `path.join("a", "b")`, `io.println("Hello")`, and `process.arg_count()` work from any directory.
  Unqualified math, I/O, and process names remain compatibility aliases for older programs.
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
downloaded dependencies. Bundled modules use `import math;`, `import path;`, `import io;`, or `import process;`.
See the [module reference](../reference/concepts/modules.md) for exact rules.

## Practice

- Create a local module exporting a `double` function and call it from `main`.
- Add a public struct and construct it in the importing file.
- Remove `pub` from a declaration to see the visibility diagnostic.
- Put the module in a subdirectory and update the relative import path.

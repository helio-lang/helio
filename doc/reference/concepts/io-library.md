# I/O library

`import io;` exposes console and file operations through the `io` namespace
from any source directory. Imports precede declarations.
The signatures and public exports are declared in [`stdlib/io.hlo`](../../../stdlib/io.hlo).
They bind to compiler intrinsics; the `any` printing parameter accepts exactly
one `int`, `float`, `bool`, or `string`.

```helio
import io;

func main() {
    io.print("Count: ");
    io.println(3);
    io.println("Done");
}
```

This prints `Count: 3` and `Done` on separate lines.
[Complete example](../../examples/io/printing_to_stdout.hlo).

## Exports

| Operations | Canonical contracts |
| --- | --- |
| Console output | [io.print](../builtins/print.md), [io.println](../builtins/println.md), [io.eprint](../builtins/eprint.md), [io.eprintln](../builtins/eprintln.md) |
| Console input | [io.read_line](../builtins/read-line.md) |
| Whole files | [io.read_file](../builtins/read-file.md), [io.write_file](../builtins/write-file.md) |
| Open a stream | [io.file_open_read](../builtins/file-open-read.md), [io.file_open_write](../builtins/file-open-write.md), [io.file_open_append](../builtins/file-open-append.md) |
| Use a stream | [io.file_read_line](../builtins/file-read-line.md), [io.file_write](../builtins/file-write.md), [io.file_close](../builtins/file-close.md) |

Calls accept positional arguments with the existing intrinsic type rules.
Printing accepts exactly one `int`, `float`, `bool`, or `string`. Invalid
argument counts and types fail before native compilation. There is no implicit
formatting of composite values. Qualified reads retain the same automatic text
storage as their global aliases. File errors still trap; these operations do
not return recoverable I/O errors.

## Compatibility

All thirteen unqualified names remain temporary compatibility aliases and work
without an import. They have identical behavior and do not emit deprecation
warnings yet. Prefer qualified calls in new code; eventual removal requires a
separate deprecation decision. The individual contract pages keep their existing
URLs so older links continue to work.

Process arguments and exit status belong to the separate
[`process` library](process-library.md). The `io` module does not export
those functions or arbitrary builtins. Lexical path operations remain in
[`path`](path-library.md). A missing `io` import or unknown export is a
compile-time error. Duplicate imports and module-name conflicts follow the
existing [module rules](modules.md).

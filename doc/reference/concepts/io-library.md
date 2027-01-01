# I/O library

`import io;` exposes console and file operations through the `io` namespace
from any source directory. Imports precede declarations.
The signatures and public exports are declared in [`stdlib/io.hlo`](../../../stdlib/io.hlo).
They bind to compiler intrinsics; the `any` printing parameter accepts exactly
one `int`, `float`, `bool`, or `string`.

```helio
import io;

@uses console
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
| Recoverable whole files | [io.read_file_result](../builtins/read-file-result.md), [io.write_file_result](../builtins/write-file-result.md), and [`io.IoError`](../types/io-error.md) |
| File metadata | [io.metadata](../builtins/metadata.md) and [`io.FileMetadata`](../types/file-metadata.md) |
| Filesystem queries | [io.exists](../builtins/exists.md), [io.is_file](../builtins/is-file.md), [io.is_directory](../builtins/is-directory.md) |
| Directory operations | [io.read_dir](../builtins/read-dir.md), [io.create_dir](../builtins/create-dir.md), [io.create_dir_all](../builtins/create-dir-all.md), [io.remove_file](../builtins/remove-file.md), [io.remove_dir](../builtins/remove-dir.md), [io.rename](../builtins/rename.md) |
| Scoped streams | [`stream`](../keywords/stream.md) (read, write, append) opening a checked [`io.Stream`](../types/io-stream.md) with guaranteed cleanup |
| Open a typed stream | [io.open_read](../builtins/open-read.md), [io.open_write](../builtins/open-write.md), [io.open_append](../builtins/open-append.md) |
| Use a typed stream | [io.stream_read_line](../builtins/stream-read-line.md), [io.stream_write](../builtins/stream-write.md), [io.stream_close](../builtins/stream-close.md) |
| Legacy integer streams | [io.file_open_read](../builtins/file-open-read.md), [io.file_open_write](../builtins/file-open-write.md), [io.file_open_append](../builtins/file-open-append.md), [io.file_read_line](../builtins/file-read-line.md), [io.file_write](../builtins/file-write.md), [io.file_close](../builtins/file-close.md) |

## Effects

Console operations require the `console` effect: `io.print`, `io.println`,
`io.eprint`, `io.eprintln`, and `io.read_line`. Every whole-file, filesystem
query, directory, legacy file, and typed stream operation requires `filesystem`, and a
[`stream`](../keywords/stream.md) scope requires `filesystem` even when it
calls no explicit file function because it opens and closes the handle
implicitly. A function that calls any of these operations declares a covering
[`@uses`](../keywords/uses.md) contract (for example `@uses console` or
`@uses console, filesystem`); helpers and callers must cover the same effects
transitively. See [function effect contracts](effect-contracts.md).

Calls accept positional arguments with the existing intrinsic type rules.
Printing accepts exactly one `int`, `float`, `bool`, or `string`. Invalid
argument counts and types fail before native compilation. There is no implicit
formatting of composite values. Qualified reads retain the same automatic text
storage and lifetime checks.

The original whole-file, console, and legacy integer stream operations keep
their trapping contracts. The additive `read_file_result` and
`write_file_result` operations report path, open, seek, size, read, write,
flush, and close failures as `result` values carrying
[`io.IoError`](../types/io-error.md); allocation failure still traps. See
[recoverable whole-file I/O](../types/io-error.md) and the
[recoverable file example](../../examples/io/recoverable_whole_file.hlo).

Metadata and filesystem queries are recoverable. `io.metadata(path)` follows
symbolic links and returns `result[io.FileMetadata, io.IoError]` with size,
POSIX permission bits, regular-file and directory flags, and millisecond
access/change/modification timestamps; missing paths are `stat`/`not_found`
errors. `io.exists`, `io.is_file`, and `io.is_directory` report `ok(false)` for
a missing path and `err(io.IoError)` for unexpected failures.

Directory operations are recoverable from the start.
`io.create_dir`, `io.create_dir_all`, `io.remove_file`, `io.remove_dir`, and
`io.rename` return `ok(true)` or a typed error. `io.read_dir(path, memory)`
returns `result[owned[string], io.IoError]`: the array, its copied names, and
error strings live in `memory`, names are sorted raw entry names excluding `.`
and `..`, and the result follows normal scoped ownership rules. All of these
operations require the `filesystem` effect. `io.IoError` keeps stable
`operation`/`kind` categories for program logic, adds a host `code` integer
when a system error was mapped, and includes finer kinds such as
`cross_device`, `symlink_loop`, `invalid_input`, `busy`,
`too_many_open_files`, and `file_too_large`. See the
[metadata example](../../examples/io/file_metadata.hlo) and the
[filesystem example](../../examples/io/filesystem_operations.hlo).

For incremental streams, use the typed move-only [`io.Stream`](../types/io-stream.md)
handle. A [`stream`](../keywords/stream.md) scope opens one of the read, write,
or append modes, binds the handle immutably for the block, and closes it exactly
once on normal completion, early `return`, `?` propagation, and loop exits
inside the block. Its value is `result[bool, io.IoError]`: open failures do not
run the body, and a close failure is represented even when the body succeeds or
fails. Close errors take precedence and preserve a body error summary in
`message`. Discarding the scope result is rejected at compile time: bind it,
match it, return it, or propagate it with `?`, including when the body returns
early and a failed open could skip it. Scoped handles cannot be copied, moved,
returned inside tagged values, stored in aggregates, or closed manually.
`break` and `continue` cannot leave an active stream scope; loops inside the
block work normally.

The explicit typed functions `io.open_read`, `io.open_write`, and
`io.open_append` trap on open failure for advanced control.
`io.stream_read_line` and `io.stream_write` borrow a handle and return
`result` values with `io.IoError`; `io.stream_close` consumes the handle and
returns a close result. The checker rejects use after explicit close and double
close as moved-handle errors, and handles cannot be duplicated. Arenas release
memory only: destroying an arena never closes a stream. The older `io.file_*`
functions remain as trapping compatibility APIs using integer identifiers;
new code should use the typed scoped API. See the
[scoped stream example](../../examples/io/scoped_streams.hlo).

## Compatibility

Unqualified calls are rejected. Import `io` and qualify each call. The individual contract pages keep their existing URLs so older links continue to work.

Process arguments and exit status belong to the separate
[`process` library](process-library.md). The `io` module does not export
those functions or arbitrary builtins. Lexical path operations remain in
[`path`](path-library.md). A missing `io` import or unknown export is a
compile-time error. Duplicate imports and module-name conflicts follow the
existing [module rules](modules.md).

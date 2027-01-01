# Path library

The bundled [`stdlib/path.hlo`](../../../stdlib/path.hlo) module offers lexical
path operations. Import it with `import path;`; the namespace is `path`.
It reads no files and does not resolve `.` or `..`, symlinks, or repeated
internal separators. Paths use `/` on every platform and are byte strings;
an embedded NUL has no special meaning until a path is passed to an I/O API.
Filesystem queries and directory operations live in the `io` library, require
the `filesystem` effect, and return recoverable [`io.IoError`](../types/io-error.md)
results: use `io.exists`, `io.is_file`, `io.is_directory`, `io.read_dir`, and
the directory mutation functions after importing `io`.

| Function | Result |
| --- | --- |
| `path.is_absolute(path: string) -> bool` | Whether the first byte is `/` |
| `path.join(parent: string, child: string) -> string` | Append one separator if needed; an absolute child replaces the parent |
| `path.filename(path: string) -> string` | Final component after ignoring trailing separators; empty for `/` or empty input |
| `path.parent(path: string) -> string` | Prefix before the final component; `.` for a bare name or empty input, `/` for root |
| `path.extension(path: string) -> string` | Final suffix starting at the last dot, or empty; a leading dot alone is not an extension |
| `path.stem(path: string) -> string` | Filename without its final extension |

`join("a/", "b")` yields `a/b`; `join("a", "/b")` yields `/b`.
An empty child leaves the parent unchanged. Trailing separators are ignored
for `filename`, `parent`, `extension`, and `stem`. The returned strings can
be stored and returned like ordinary text; slices are copied into caller
storage when needed.

## Example

```helio
import io;

import path;

@uses console
func main() {
    val report = path.join("reports", "summary.txt");
    io.println(path.filename(report));
    io.println(path.extension(report));
}
```

Run the [complete example](../../examples/io/path_parts.hlo) from the
repository root.

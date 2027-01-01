# `io.write_file`

Use `import io;` and the qualified call. Unqualified calls are rejected.
See the [I/O library](../concepts/io-library.md).

`io.write_file(path: string, content: string) -> void`

Creates or truncates a binary file and writes all content bytes, including
NULs. NUL paths and I/O failures trap; a failed write can leave a partial or
truncated target. Relative paths use the process working directory. For a
recoverable `result[int, io.IoError]` return, use
[`io.write_file_result`](write-file-result.md).

## Example

Run in a scratch directory. This creates or replaces `note.txt` and prints `hello`. The file already contains a newline, so `print` avoids adding another.

```helio
import io;

@uses console, filesystem
func main() {
    io.write_file("note.txt", "hello\n");
    io.print(io.read_file("note.txt"));
}
```

Requires the `filesystem` effect in the calling function; declare it with [`@uses`](../keywords/uses.md). See [function effect contracts](../concepts/effect-contracts.md).

[Complete example](../../examples/io/copy_whole_file.hlo)

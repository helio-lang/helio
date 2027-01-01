# `io.read_file`

Use `import io;` and the qualified call. Unqualified calls are rejected.
See the [I/O library](../concepts/io-library.md).

`io.read_file(path: string) -> string`

Reads a whole binary file. The result preserves NUL bytes and uses
[automatic text storage](../concepts/string-interpolation.md#automatic-text-storage).
A NUL in `path`, a directory path, inability to seek/read/close, or allocation
failure traps. Relative paths use the process working directory. For a
recoverable `result[string, io.IoError]` return, use
[`io.read_file_result`](read-file-result.md).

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

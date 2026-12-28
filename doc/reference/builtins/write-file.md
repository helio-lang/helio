# `io.write_file`

Use `import io;` and the qualified call. The global `write_file` remains a
temporary compatibility alias without warnings; prefer `io.write_file` in new code.
See the [I/O library](../concepts/io-library.md).

`io.write_file(path: string, content: string) -> void`

Creates or truncates a binary file and writes all content bytes, including
NULs. NUL paths and I/O failures trap; a failed write can leave a partial or
truncated target. Relative paths use the process working directory.

## Example

Run in a scratch directory. This creates or replaces `note.txt` and prints `hello`. The file already contains a newline, so `print` avoids adding another.

```helio
import io;

func main() {
    io.write_file("note.txt", "hello\n");
    io.print(io.read_file("note.txt"));
}
```

[Complete example](../../examples/io/copy_whole_file.hlo)

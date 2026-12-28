# `io.file_write`

Use `import io;` and the qualified call. The global `file_write` remains a
temporary compatibility alias without warnings; prefer `io.file_write` in new code.
See the [I/O library](../concepts/io-library.md).

`io.file_write(file: int, content: string) -> void`

Writes exactly the supplied bytes, including NULs, to a write or append stream.
A closed, invalid, or read-only identifier and any I/O failure trap.

## Example

Run in a scratch directory. Opening for writing replaces `notes.txt`. Close the first stream before reopening for append to keep the first line. The final read prints `one` and `two` on separate lines.

```helio
import io;

func main() {
    val first = io.file_open_write("notes.txt");
    io.file_write(first, "one\n");
    io.file_close(first);
    val next = io.file_open_append("notes.txt");
    io.file_write(next, "two\n");
    io.file_close(next);
    io.print(io.read_file("notes.txt"));
}
```

[Complete example](../../examples/io/streaming_files.hlo)

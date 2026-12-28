# `io.file_open_append`

Use `import io;` and the qualified call. The global `file_open_append` remains a
temporary compatibility alias without warnings; prefer `io.file_open_append` in new code.
See the [I/O library](../concepts/io-library.md).

`io.file_open_append(path: string) -> int`

Opens a binary file for append, creating it when needed. It returns an
identifier for [`file_write`](file-write.md); NUL paths and open failures trap.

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

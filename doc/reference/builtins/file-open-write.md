# `io.file_open_write`

Use `import io;` and the qualified call. The global `file_open_write` remains a
temporary compatibility alias without warnings; prefer `io.file_open_write` in new code.
See the [I/O library](../concepts/io-library.md).

`io.file_open_write(path: string) -> int`

Creates or truncates a binary file for [`file_write`](file-write.md), returning
its stream identifier. NUL paths and open failures trap. Close it explicitly.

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

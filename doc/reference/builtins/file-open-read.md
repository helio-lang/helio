# `io.file_open_read`

Use `import io;` and the qualified call. The global `file_open_read` remains a
temporary compatibility alias without warnings; prefer `io.file_open_read` in new code.
See the [I/O library](../concepts/io-library.md).

`io.file_open_read(path: string) -> int`

Opens an existing binary file for [`file_read_line`](file-read-line.md),
returning its stream identifier. NUL paths and open failures trap. Close the
identifier with [`file_close`](file-close.md).

## Example

Given a `notes.txt` whose first line is `hello`, this prints `hello`. An empty file prints `empty file`. Both branches reach the close call.

```helio
import io;

func main() {
    val input = io.file_open_read("notes.txt");
    match io.file_read_line(input) {
        some(line) { io.println(line); }
        none { io.println("empty file"); }
    }
    io.file_close(input);
}
```

[Complete example](../../examples/io/streaming_files.hlo)

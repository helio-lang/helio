# `io.file_read_line`

Use `import io;` and the qualified call. The global `file_read_line` remains a
temporary compatibility alias without warnings; prefer `io.file_read_line` in new code.
See the [I/O library](../concepts/io-library.md).

`io.file_read_line(file: int) -> option[string]`

Reads the next line from a read stream. Its line and EOF rules match
[`read_line`](read-line.md). A closed, invalid, or write-only identifier traps.

The returned bytes follow the [automatic text storage rules](../concepts/string-interpolation.md#automatic-text-storage).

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

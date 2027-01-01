# `io.file_open_read`

Use `import io;` and the qualified call. Unqualified calls are rejected.
See the [I/O library](../concepts/io-library.md).

`io.file_open_read(path: string) -> int`

Opens an existing binary file for [`file_read_line`](file-read-line.md),
returning its stream identifier. NUL paths and open failures trap. Close the
identifier with [`file_close`](file-close.md).

## Example

Given a `notes.txt` whose first line is `hello`, this prints `hello`. An empty file prints `empty file`. Both branches reach the close call.

```helio
import io;

@uses console, filesystem
func main() {
    val input = io.file_open_read("notes.txt");
    match io.file_read_line(input) {
        some(line) { io.println(line); }
        none { io.println("empty file"); }
    }
    io.file_close(input);
}
```

Requires the `filesystem` effect in the calling function; declare it with [`@uses`](../keywords/uses.md). See [function effect contracts](../concepts/effect-contracts.md).

[Complete example](../../examples/io/streaming_files.hlo)

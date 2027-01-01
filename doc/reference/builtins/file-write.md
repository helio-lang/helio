# `io.file_write`

Use `import io;` and the qualified call. Unqualified calls are rejected.
See the [I/O library](../concepts/io-library.md).

`io.file_write(file: int, content: string) -> void`

Writes exactly the supplied bytes, including NULs, to a write or append stream.
A closed, invalid, or read-only identifier and any I/O failure trap.

## Example

Run in a scratch directory. Opening for writing replaces `notes.txt`. Close the first stream before reopening for append to keep the first line. The final read prints `one` and `two` on separate lines.

```helio
import io;

@uses console, filesystem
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

Requires the `filesystem` effect in the calling function; declare it with [`@uses`](../keywords/uses.md). See [function effect contracts](../concepts/effect-contracts.md).

[Complete example](../../examples/io/streaming_files.hlo)

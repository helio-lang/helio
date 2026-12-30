# Builtins

These public operations require their library import and qualified name. Ordinary builtins take only
positional arguments. The [math library](../concepts/math-library.md) also supports named calls for functions defined in Helio.
Many operations also have built-in receiver forms: explicit-argument text
`.byte(index)`/`.slice(start, end)` and parenthesis-free or empty-parenthesis
zero-argument calls such as `.parse_int`, `.capacity`, `.pop`, `.len`,
`.string`, `.clear`, `.to_int`, `.to_float`, `.abs`, `.isqrt`, `.sqrt`, and
`.floor`. Receiver forms do not require a library import; see
[receiver calls](../concepts/functions-and-calls.md#receiver-calls).

For console and file operations, use `import io;` with qualified calls such
as `io.println` and `io.read_file`. Global aliases have been removed. See the [I/O library](../concepts/io-library.md).

For command-line arguments and exit status, use `import process;` with
`process.arg_count`, `process.arg_at`, and `process.exit_code`. Global aliases have been removed. See the
[process library](../concepts/process-library.md).

## Output and process

[io.print](print.md), [io.println](println.md), [io.eprint](eprint.md), [io.eprintln](eprintln.md),
[process.arg_count](arg-count.md), [process.arg_at](arg-at.md), [process.exit_code](exit-code.md).

## Input and files

[io.read_line](read-line.md), [io.read_file](read-file.md), [io.write_file](write-file.md),
[io.read_file_result](read-file-result.md), [io.write_file_result](write-file-result.md),
[io.file_open_read](file-open-read.md), [io.file_open_write](file-open-write.md),
[io.file_open_append](file-open-append.md), [io.file_read_line](file-read-line.md),
[io.file_write](file-write.md), [io.file_close](file-close.md). The recoverable
whole-file results carry the public [`io.IoError`](../types/io-error.md) struct.

Typed scoped streams use the opaque [`io.Stream`](../types/io-stream.md):
[io.open_read](open-read.md), [io.open_write](open-write.md),
[io.open_append](open-append.md), [io.stream_read_line](stream-read-line.md),
[io.stream_write](stream-write.md), and [io.stream_close](stream-close.md). The
[`stream`](../keywords/stream.md) scope opens and closes the handle
automatically. The legacy `io.file_*` functions still use trapping integer
identifiers for compatibility.

## Text

[text.text_byte](text-byte.md), [text.text_slice](text-slice.md), [text.parse_int](parse-int.md),
[text.parse_float](parse-float.md).

## Arena storage

[arena.arena_new](arena-new.md), [arena.arena_destroy](arena-destroy.md),
[array.array_push](array-push.md), [array.array_pop](array-pop.md), [array.array_capacity](array-capacity.md),
[array.alloc](alloc.md), [array.slice](slice.md), [arena.relocate](relocate.md), [buffer.buffer_new](buffer-new.md),
[buffer.buffer_with_capacity](buffer-with-capacity.md), [buffer.buffer_len](buffer-len.md),
[buffer.buffer_capacity](buffer-capacity.md), [buffer.buffer_clear](buffer-clear.md),
[buffer.buffer_pop](buffer-pop.md), [buffer.buffer_push](buffer-push.md), [buffer.buffer_append](buffer-append.md),
[buffer.buffer_string](buffer-string.md).

## `import math;`

[math.to_int](int.md), [math.to_float](float.md),

[math.sqrt](sqrt.md), [math.floor](floor.md), [math.ceil](ceil.md), [math.round](round.md),
[math.sin](sin.md), [math.cos](cos.md), [math.pow](pow.md), [math.fabs](fabs.md), [math.abs_int](abs-int.md),
[math.min_int](min-int.md), [math.max_int](max-int.md), [math.clamp_int](clamp-int.md), [math.gcd](gcd.md),
[math.lcm](lcm.md), [math.isqrt](isqrt.md), and [math.clamp_float](clamp-float.md).

The compiler's internal bridge functions are intentionally not public language
features; their implementation documentation remains in the source tree.

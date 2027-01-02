# Builtins

These public operations require their library import and qualified name. Ordinary builtins take only
positional arguments. The [math library](../concepts/math-library.md) also supports named calls for functions defined in Helio.
Many operations also have built-in receiver forms: explicit-argument text
`.byte(index)`/`.slice(start, end)` and parenthesis-free or empty-parenthesis
zero-argument calls such as `.parse_int`, `.capacity`, `.pop`, `.len`,
`.string`, `.clear`, `.to_int`, `.to_float`, `.abs`, `.isqrt`, `.sqrt`, and
`.floor`. Receiver forms do not require a library import; see
[receiver calls](../concepts/functions-and-calls.md#receiver-calls).

Every I/O and process builtin has a compile-time effect contract: console
operations require `console`, file, metadata, filesystem-query, directory,
and stream operations require `filesystem`, and process operations require
`process`. Callers must declare a covering
[`@uses`](../keywords/uses.md) annotation; see
[function effect contracts](../concepts/effect-contracts.md).
For console and file operations, use `import io;` with qualified calls such
as `io.println` and `io.read_file`. Global aliases have been removed. See the [I/O library](../concepts/io-library.md).

For command-line arguments, exit status, environment lookup, and child process
execution, use `import process;` with `process.arg_count`, `process.arg_at`,
`process.exit_code`, `process.env`, and `process.run`. Global aliases have been
removed. See the [process library](../concepts/process-library.md).

## Output and process

[io.print](print.md), [io.println](println.md), [io.eprint](eprint.md), [io.eprintln](eprintln.md),
[process.arg_count](arg-count.md), [process.arg_at](arg-at.md), [process.exit_code](exit-code.md),
[process.env](process-env.md), [process.run](process-run.md). The child result uses
[`process.ProcessStatus`](../types/process-status.md) and
[`process.ProcessError`](../types/process-error.md).

## Input and files

[io.read_line](read-line.md), [io.read_file](read-file.md), [io.write_file](write-file.md),
[io.read_file_result](read-file-result.md), [io.write_file_result](write-file-result.md),
[io.metadata](metadata.md), [io.exists](exists.md), [io.is_file](is-file.md), [io.is_directory](is-directory.md),
[io.read_dir](read-dir.md), [io.create_dir](create-dir.md),
[io.create_dir_all](create-dir-all.md), [io.remove_file](remove-file.md),
[io.remove_dir](remove-dir.md), [io.rename](rename.md),
[io.file_open_read](file-open-read.md), [io.file_open_write](file-open-write.md),
[io.file_open_append](file-open-append.md), [io.file_read_line](file-read-line.md),
[io.file_write](file-write.md), [io.file_close](file-close.md). The recoverable
whole-file, metadata, query, and directory results carry the public
[`io.IoError`](../types/io-error.md) struct. `io.metadata` returns
[`io.FileMetadata`](../types/file-metadata.md) details (size, permissions,
kind flags, and millisecond timestamps). Directory listings use
`io.read_dir(path, memory)`, which allocates a sorted `owned[string]` array in
the supplied arena. Every query, metadata, and directory operation requires the
`filesystem` effect.

Typed scoped streams use the opaque [`io.Stream`](../types/io-stream.md):
[io.open_read](open-read.md), [io.open_write](open-write.md),
[io.open_append](open-append.md), [io.stream_read_line](stream-read-line.md),
[io.stream_write](stream-write.md), and [io.stream_close](stream-close.md). The
[`stream`](../keywords/stream.md) scope opens and closes the handle
automatically. The legacy `io.file_*` functions still use trapping integer
identifiers for compatibility.

## Text

[text.byte](text-byte.md), [text.slice](text-slice.md), [text.parse_int](parse-int.md),
[text.parse_float](parse-float.md).

## Hashing, maps, and sets

[hash.key](hash-key.md) provides deterministic hashing for `int`, `bool`,
`string`, and fieldless `enum` map keys.

Typed arena-backed maps use `import map;`:
[map.new](map-new.md), [map.len](map-len.md), [map.get](map-get.md),
[map.set](map-set.md), [map.remove](map-remove.md), [map.contains](map-contains.md),
[map.clear](map-clear.md), [map.keys](map-keys.md), and [map.values](map-values.md).
Their fixed key/value, ownership, hash/equality, and insertion-order contract
is in the [maps type reference](../types/maps.md).

Typed arena-backed sets use `import set;`:
[set.new](set-new.md), [set.len](set-len.md), [set.add](set-add.md),
[set.insert](set-insert.md), [set.remove](set-remove.md),
[set.contains](set-contains.md), [set.clear](set-clear.md),
[set.items](set-items.md), [set.values](set-values.md), and
[set.to_array](set-to-array.md). Their shared key rules, copy-on-insert
ownership, hash/equality, insertion-order snapshots, and diagnostics follow
the [sets type reference](../types/sets.md).

## Arena storage

[arena.new](arena-new.md), [arena.destroy](arena-destroy.md),
[array.push](array-push.md), [array.pop](array-pop.md), [array.capacity](array-capacity.md),
[array.alloc](alloc.md), [array.slice](slice.md), [arena.relocate](relocate.md), [buffer.new](buffer-new.md),
[buffer.with_capacity](buffer-with-capacity.md), [buffer.len](buffer-len.md),
[buffer.capacity](buffer-capacity.md), [buffer.clear](buffer-clear.md),
[buffer.pop](buffer-pop.md), [buffer.push](buffer-push.md), [buffer.append](buffer-append.md),
[buffer.string](buffer-string.md).

## `import math;`

[math.to_int](int.md), [math.to_float](float.md),

[math.sqrt](sqrt.md), [math.floor](floor.md), [math.ceil](ceil.md), [math.round](round.md),
[math.sin](sin.md), [math.cos](cos.md), [math.pow](pow.md), [math.fabs](fabs.md), [math.abs_int](abs-int.md),
[math.min_int](min-int.md), [math.max_int](max-int.md), [math.clamp_int](clamp-int.md), [math.gcd](gcd.md),
[math.lcm](lcm.md), [math.isqrt](isqrt.md), and [math.clamp_float](clamp-float.md).

The compiler's internal bridge functions are intentionally not public language
features; their implementation documentation remains in the source tree.

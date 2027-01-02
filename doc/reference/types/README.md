# Types

Helio is statically typed. Types must match exactly unless a documented
operation defines another rule; there are no implicit coercions.

| Family | Types | Reference |
| --- | --- | --- |
| Primitives | `int`, `float`, `bool`, `string`, `void` | [Primitive values](primitive-values.md) |
| Fixed-size sequence | `[T; N]`, plus parameter-only `[T]` specialization | [Arrays](arrays.md) |
| Named aggregates | Value structs and move-only owner structs | [Structs](structs.md) |
| Fieldless enums | Named value types with a finite set of cases | [Enums](../keywords/enum.md) |
| Tagged outcomes | `option[T]`, `result[T, E]` | [Options and results](tagged-types.md) |
| File and directory I/O error | `io.IoError` from bundled `io` | [I/O errors](io-error.md) |
| File metadata | `io.FileMetadata` from bundled `io` | [File metadata](file-metadata.md) |
| Child process outcome | `process.ProcessStatus` from bundled `process` | [Process status](process-status.md) |
| Child launch failure | `process.ProcessError` from bundled `process` | [Process error](process-error.md) |
| Typed file stream | `io.Stream` from bundled `io` | [Stream handle](io-stream.md) |
| Transferable ownership | `arena_owner` | [Arena owners](arena-owner.md) |
| Arena-backed storage | `owned[T]`, `view[T]`, `owned[buffer]`, `map[K, V]`, `set[K]`, `arena` (capability parameter) | [Scoped handles](scoped-handles.md), [Maps](maps.md), [Sets](sets.md) |

See [bindings and mutability](../concepts/bindings-and-mutability.md) for
type inference and annotations, and the [Helio Book](../../cookbook/README.md)
for guided lessons.

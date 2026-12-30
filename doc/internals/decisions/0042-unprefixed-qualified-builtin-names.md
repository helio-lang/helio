# 0042 — Remove repeated module names from qualified builtins

Accepted. Supersedes the name-preservation clause of
[0029](0029-qualified-standard-libraries.md).

Public builtin names should not repeat their qualifying module name. Rename
the following 16 calls, keeping their signatures and behavior:

| Module | Old functions | New functions |
| --- | --- | --- |
| `arena` | `arena_new`, `arena_destroy` | `new`, `destroy` |
| `array` | `array_push`, `array_pop`, `array_capacity` | `push`, `pop`, `capacity` |
| `buffer` | `buffer_new`, `buffer_with_capacity`, `buffer_len`, `buffer_capacity`, `buffer_clear`, `buffer_pop`, `buffer_push`, `buffer_append`, `buffer_string` | `new`, `with_capacity`, `len`, `capacity`, `clear`, `pop`, `push`, `append`, `string` |
| `text` | `text_byte`, `text_slice` | `byte`, `slice` |

For example, write `buffer.new()`, `buffer.push(b, value)`, and
`text.slice(value, start, end)`. Existing concise calls such as `array.alloc()`
and `array.slice()` establish this convention. Names whose prefix identifies a
distinct operation family within a module, such as `io.file_read_line`, are
outside this decision. Receiver forms such as `b.pop` remain available with
their existing semantics.

This is an intentional source-breaking rename. Do not retain public aliases:
qualified standard-library calls already use a no-alias policy. Update the
bundled declarations, compiler recognition and diagnostics, shipped sources,
tests, reference pages, cookbook, examples, and indexes as one migration.
Preserve stable builtin reference page URLs when practical. Ensure the old
qualified spellings are rejected and the new spellings work in both hosted
compiler stages. Verify the standard test suite, documentation checks, and
bootstrap parity before treating the migration as complete.

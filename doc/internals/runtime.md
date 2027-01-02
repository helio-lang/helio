# C99 runtime

`runtime/helio_rt.h` is a header-only C99 runtime included in generated programs and compiler binaries. The private `runtime/helio_host.h` header is included only by internal compiler builds and provides narrow model-context marshalling, request-error guards, the codegen output stream, and OS/process/stdio/time bindings; hosted Stages 1 and 2 include it without linking any `stage0/` compiler support files. It provides the minimum dynamic facilities Helio code needs: checked arithmetic/indexing, strings, formatting/interpolation, arenas/views, buffers, streams/files, arguments, status exits, and deterministic map-key hashing. `runtime/helio_math.h` provides the math bridge and constants; generated math programs link `-lm`. The bounded float-literal helpers copy token spans before calling `strtod`, return the converted value for codegen, and expose finite/`ERANGE`/nonzero status flags for parser validation without changing `text.parse_float`'s stricter all-`ERANGE` rejection.

Key representations are `HString` (bytes plus length), `HView` (data, length, element size), `HArena`/chunks, `HByteBuffer`, tagged checked-result structs used by fallible builtins, `HIoResult` for recoverable whole-file and directory-operation lowering, `HDirResult` for directory listings, `HMetadataResult` for metadata queries, `HProcessResult` for synchronous public child-process execution (status plus launch error), `HStreamStatus` for typed stream operations, and `HFileStream` (aliased as `HStream`). Runtime failure uses `h_fail` and terminates; compile-time errors must instead be diagnosed by the compiler. Recoverable whole-file, metadata, directory, and process helpers return `HIoResult`/`HMetadataResult`/`HProcessResult` (including a bool payload for queries and mutations) and stream helpers return `HStreamStatus`, each with stable operation/kind strings, a host `code` integer (0 for non-host validation failures), and destination-arena error text (or process storage when NULL). `h_process_run_result` validates program and argument bytes, searches `PATH` without a shell fallback, reports child `exec` errno through a close-on-exec pipe, waits and reaps the direct child (`waitpid` retried on `EINTR`), and maps exit status or signal termination to `ProcessStatus`. `h_process_env`/`h_process_env_in` validate non-empty names without NUL or `=`, call `getenv` only for valid names, return `none` for unset or invalid names, and copy present values with `h_result_copy` into the destination arena or process storage, preserving explicit empty values. `h_hash_key_mix`, `h_hash_key_from_bits`, `h_hash_key_int`, and `h_hash_key_string` implement the deterministic M1 key-hashing contract with wrapping 64-bit SplitMix64 finalization, an FNV-1a byte loop, and a defined boundary-safe mapping from unsigned hash bits to the signed `int` result pattern; they allocate nothing and never trap for supported keys. These public runtime helpers are independent from the compiler-only `h_host_process_run` and `h_host_getenv` shims in `runtime/helio_host.h`. `h_read_dir_result` uses POSIX `opendir`/`readdir`/`closedir`, copies sorted entry names into the supplied arena, excludes `.` and `..`, and reports open, read_dir, and close failures separately. `h_metadata_result` uses `stat`, follows symbolic links, reports byte size, low mode bits `07777`, regular-file/directory flags, and millisecond epoch timestamps. On Apple platforms, `runtime/helio_rt.h` requests `_DARWIN_C_SOURCE` before including system headers so strict C99 exposes the `st_*timespec` fields it reads for those timestamps. The runtime maps `ENOTDIR`, `EEXIST`, `ENOTEMPTY`, `EXDEV`, `ELOOP`, `EINVAL`, `EBUSY`/`ETXTBSY`, `EMFILE`/`ENFILE`, and `EFBIG` to the stable `not_directory`, `already_exists`, `not_empty`, `cross_device`, `symlink_loop`, `invalid_input`, `busy`, `too_many_open_files`, and `file_too_large` kinds.

Typed stream records stay linked until process exit so closed handles can be
rejected without reading freed memory. `h_stream_close_result_in` performs the
single close attempt, records close failure in `HStreamStatus`, and marks the
record closed. `h_stream_combine` and `h_stream_merge_body` preserve nested
close failures and append body-error details when close errors take precedence.
Arenas own memory only and never close streams.

`h_allocate` deliberately retains ordinary text allocations until process exit.
For local text the emitter selects arena-aware helpers with the selected function, iteration or result arena. File reads place both
the terminated path and result in that arena. Line reads grow a temporary
buffer there. Buffer snapshots copy the exact byte length independently of
the buffer owner. Whole-file readers reject directories via `fstat` before seeking, so filesystems that report an enormous directory size cannot trigger a bogus allocation; recoverable reads report `read`/`is_directory` and trapping reads fail cleanly. The ordinary helpers remain available for escaping results.
The borrowed result destination may be NULL. The text helpers dispatch
to process storage before any arena allocation. `h_result_copy` uses the
byte length and preserves embedded NULs. Empty copies use static storage.
Arenas are unlinked on lexical cleanup or owner destruction. `h_view_slice` handles both
full views (`0` through the captured source length) and explicit subranges
without copying elements. `h_arena_relocate` can promote the
active inner arena into its direct enclosing arena by linking chunk chains
without copying. A consumed arena forwards later buffer growth to the
destination; its record is reclaimed with that destination. `HView` bounds
checks are a runtime defense in addition to checker rules. Buffers are
arena-backed and intentionally not general heap objects.

The runtime is a thin implementation boundary, not an independent standard library specification. Public names, types, and failure behavior are documented in [builtins](../reference/builtins/README.md). Keep it C99, dependency-free apart from the C/POSIX facilities already used by the project, and compatible with `-Wall -Wextra -Werror -pedantic`.

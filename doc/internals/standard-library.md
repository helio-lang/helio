# Standard library and builtin bridge

Helio’s public builtin inventory is maintained in the [builtin reference](../reference/builtins/README.md); bundled modules such as `stdlib/math.hlo` and `stdlib/io.hlo` carry checked Helio declarations. `io.IoError`, `io.FileMetadata`, `process.ProcessError`, and `process.ProcessStatus` are public module structs attached by the program/builtin catalog before their native signatures are validated; `io.Stream` is an opaque compiler-installed `T_STREAM` type attached to the bundled `io` module, not a user-constructible struct. Filesystem queries and directory mutations reuse the `result[bool, io.IoError]` tagged shape; `io.metadata` returns `result[io.FileMetadata, io.IoError]` and lowers through the private `HMetadataResult` runtime record; `io.read_dir` returns `result[owned[string], io.IoError]`, whose catalog entry carries a result lifetime pointing at its explicit `memory: arena` parameter and lowers through the private `HDirResult` runtime record. `process.run` takes a program string and explicit `view[string]` arguments, returns `result[process.ProcessStatus, process.ProcessError]`, and lowers through the private `HProcessResult` runtime record; its synchronous child wait/reap contract and inherited standard streams are documented in the process reference and ADR 0061. `process.env` takes a name string, returns `option[string]`, and lowers through `HCheckedString`/`h_process_env` helpers that copy successful values into automatic result storage or process storage; invalid names return `none`, and the compiler-internal `host_getenv` bridge remains private. A full environment map snapshot remains pending PC3 after typed maps. `io.IoError` and `process.ProcessError` carry `operation`, `kind`, `message`, and host error `code`. `import math;` connects to `runtime/helio_math.h`/`libm` for implementation.

Every public and internal intrinsic has a runtime-owned effect contract in the
catalog. Console bindings (`print`, `println`, `eprint`, `eprintln`,
`read_line`, and internal stdin/stdout helpers) carry `console`; whole-file and
stream file operations, metadata queries, filesystem queries and directory operations, and filesystem host helpers carry `filesystem`; process
arguments/status, `process.run`, environment, and internal child-process
helpers carry `process`; the clock helper carries `clock`. Internal compiler diagnostic/context close
helpers conservatively carry their conditional instrumentation effects, and
`host_guard_check` carries the union of the nested checker callback's effects.
Bundled native declarations repeat those effects with `@provides`; the
compiler rejects missing, extra, or mismatched annotations. Only modules loaded
through canonical bundled imports receive trusted-library identity, so user
files and relative paths cannot claim `@provides` or native declarations.

In hosted Stages 1 and 2, `compiler/program.hlo` installs the public and
internal intrinsic catalog and module exports in Helio; Stage 0 keeps an
equivalent C seed catalog only for the bootstrap subset (bundled
`arena`/`array`/`buffer`/`io`/`process`/`text` imports). The Helio C99 emitter (with the Stage 0 seed emitter matching it during bootstrap) lowers public intrinsics to `runtime/helio_rt.h`. This gives the checker exact signatures before code generation while keeping generated programs linked only against their C99 runtime header. Categories include output, arguments and exit status, synchronous child process execution, whole-file and streaming I/O, file metadata, filesystem queries and directory operations, text inspection/parsing, arena allocation/views and nested relocation, reusable buffers, and numeric math. Internal compiler-only host bindings are installed only for compiler bundle builds and resolve to the narrow `runtime/helio_host.h` shim.

When adding a builtin, define its public contract in a dedicated reference page and index it; install and type it in the compiler; lower it; add runtime support if necessary; add direct and negative tests; and update examples/cookbook only when it is helpful for learning. If a builtin is instead appropriate as portable Helio library code, prefer `stdlib/`—but account for module/import and bootstrap consequences. Filesystem query and directory operations demonstrate the pattern: declarations in `stdlib/io.hlo`, catalog entries and `filesystem` contracts in hosted `compiler/program.hlo` and the Stage 0 seed, result-specialized lowering in both C emitters, and runtime helpers in `runtime/helio_rt.h`.

The project does not claim a package manager or a general module ecosystem. User modules are local relative `.hlo` imports with explicit `pub` exports; see the reference for their contract.

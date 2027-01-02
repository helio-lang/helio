# Language capability comparison

This matrix compares the current Helio development branch with C99, Go, Rust, Zig, and
Odin. It describes built-in language and standard-library capabilities, not
performance, ecosystem size, or production readiness. **Planned** means a
feature is on the [prioritized backlog](features.md#remaining-work-in-priority-order)
but is not implemented; **Partial** means a more restricted facility exists.

| Capability | Helio | C99 | Go | Rust | Zig | Odin |
| --- | --- | --- | --- | --- | --- | --- |
| Native compilation | Yes (via C99) | Yes | Yes | Yes | Yes | Yes |
| Reproducible C99 backend output | Yes (reachable functions/types only, stable collision-free module/name/generic identifiers, deterministic order, function-local temporaries, logical runtime diagnostic paths, optional `--strip-paths`; checked arithmetic retained) | Yes (manual build hygiene) | Yes (compiler-managed) | Yes (compiler-managed) | Yes (compiler-managed) | Yes (compiler-managed) |
| Self-hosted compiler | Yes (lexer, parser, checker, semantic/layout and context policy, builtin catalog, ordered C99 emission, diagnostics, source/module loading, overlays, request-local checking, CLI dispatch, and stdio LSP transport in Helio; hosted Stages 1–2 link only narrow internal runtime host bindings and no `stage0/` support files and form a byte-identical fixpoint; Stage 0 is an enforced bootstrap-only C seed for one root plus bundled compiler imports in internal mode) | Varies | Yes | Yes | Yes | Yes |
| Static typing | Yes | Yes | Yes | Yes | Yes | Yes |
| Integer limit constants | Yes (`int.min_value`, `int.max_value`) | Yes (limits macros) | Yes (math constants) | Yes (`i64::MIN`, `i64::MAX`) | Yes (`std.math`) | Yes (`core:math`) |
| Fixed-width integer types | Planned (FW1: `int8`/`int16`/`int32`/`int64` with `int` alias, `uint8`/`uint16`/`uint32`/`uint64`, contextual literals, explicit checked conversions, no implicit coercions, checked arithmetic) | Yes (`stdint.h`) | Yes (`int8`…`uint64`) | Yes (`i8`…`u64`) | Yes (`i8`…`u64`) | Yes (`i8`…`u64`) |
| Floating-point limit constants | Yes (`float.min_value`, `float.max_value`) | Yes (`float.h`) | Yes (`math` constants) | Yes (`f64::MIN`, `f64::MAX`) | Yes (`std.math`) | Yes (floating-point constants) |
| Local type inference | Yes | No | Yes | Yes | Yes | Yes |
| Named arguments and default parameters | Yes | No | No | No | No | Yes |
| Expression-oriented conditionals | Yes | Ternary operator | No | Yes | Yes | Yes |
| Value structs and fixed arrays | Yes | Yes | Yes | Yes | Yes | Yes |
| Fieldless enums | Yes (distinct named types, qualified case access, `==`/`!=`, exhaustive `match`; no payload variants, ordering, conversions, or formatting) | Yes (`enum`) | Yes (const enumerations) | Yes (`enum`) | Yes (`enum`) | Yes (`enum`) |
| Bounds-checked array indexing | Yes | No | Yes | Yes | Yes (safe modes) | Yes (default) |
| Direct array iteration | Yes (`for value in collection` over fixed arrays, `owned[T]`, and `view[T]`; immutable element binding, single evaluation, read-only borrow conflicts, copyable elements) | No (index loop) | Yes (`for ... range`) | Yes (`for x in slice`) | Yes (`for x in slice`) | Yes (`for x in slice`) |
| Length-independent fixed-array parameters | Yes (specialization) | No (pointer decay) | No (slices instead) | Yes (const generics) | Yes (comptime) | Yes (parametric types) |
| Explicit numeric conversions | Yes (`math.to_int`, `math.to_float`) | Yes | Yes | Yes | Yes | Yes |
| Integer bitwise operations and shifts | Yes (checked shifts) | Yes | Yes | Yes | Yes | Yes |
| String interpolation / formatting | Yes | Formatting functions | Formatting functions | Formatting macros | Formatting library | Formatting library |
| Tagged optional and result types | Yes | Manual | Error-return convention | Yes | Yes (optionals and error unions) | Yes (optionals and tagged unions) |
| Context-typed option/result constructors | Yes (`some`, `none`, `ok`, `err` where an expected type is known; explicit `tag` remains) | No | No | Partial (contextual construction without explicit type) | Partial (coercion to inferred error/optional type) | No |
| Exhaustive tagged-value matching | Yes (recursive nested `option`/`result` patterns with exhaustive, non-overlapping coverage) | No | No | Yes | Yes | Yes |
| Structured failure propagation | Yes (`?`) | Manual | Manual | Yes (`?`) | Yes (`try`) | Manual or `or_return` |
| Garbage collector-free | Yes | Yes | No | Yes | Yes | Yes |
| Compile-time ownership and move checks | Partial (scoped handles, owners, owner structs, move-only typed stream handles, and explicit read-only full-view slices) | No | No | Yes | No | No |
| Compile-time function effect contracts | Yes (function-level `@uses` contracts checked transitively across calls, imports, recursion, wrappers, generics, and implicit stream scopes; `@provides` restricted to compiler-resolved trusted runtime/bundled-library bindings; no runtime checks or handlers) | No | No | No (unsafe/native effects not tracked) | Partial (explicit error sets; no I/O effect tracking) | No |
| Explicit read-only full-view slices | Yes (`array.slice(source)` over owned arrays and views; owner stays usable; no copy; direct owned-to-view call arguments rejected with suggestion; same-call slice conflicts; buffers explicit) | No | Slices share backing arrays | Yes (`&[T]` borrows without transfer) | Yes (slices borrow memory) | Yes (slices borrow memory) |
| Built-in lexical arenas | Yes | No | No | No | No | No |
| Zero-copy nested lexical arena relocation | Yes | No | No | No | No | No |
| First-class transferable arena owners | [Move-only structs](reference/types/structs.md#move-only-owner-structs) carry an owner and its data, with scoped borrows and automatic cleanup | Manual allocation | No built-in arena owner | No built-in arena owner | No | No |
| Scoped temporary string storage | Arena-local `+` and interpolation, plus [automatic function, iteration and return storage](reference/concepts/string-interpolation.md) | Manual storage | GC-managed | Yes (owned strings) | Manual or allocator-backed | Manual or allocator-backed |
| Runtime-sized typed storage | Yes (local or explicit arena) | Yes | Yes | Yes | Yes | Yes |
| Automatic allocation for growable arrays and byte buffers | [Yes · copyable elements including strings](features.md#phase-5-milestones) | Manual | Yes | Yes | Yes | Yes |
| Growable typed collections | Yes ([arena-backed owned arrays](reference/builtins/array-push.md), `array.push` and `array.pop`) | Manual | Yes | Yes | Yes (allocators) | Yes |
| Deterministic map-key hashing | Yes ([`hash.key`](reference/builtins/hash-key.md) for `int`, `bool`, `string`, and fieldless enum keys; deterministic 64-bit SplitMix64/FNV-1a; rejects `float`, composites, and scoped/move-only values; no retention or allocation) | No standard hash | Built-in map hashing | Yes (`Hash`/`Eq` traits) | Yes (`std.hash`) | Yes (`map`) |
| General-purpose type generics | Partial ([generic functions](reference/concepts/functions-and-calls.md#generic-functions) with inferred or explicit arguments and defaults; [generic structs](reference/types/structs.md#generic-value-structs) with defaults; owners and associated scoped handles supported, including generic `view[T]`/`owned[T]` parameters; scoped generic returns pending) | No | Yes | Yes | Yes | Yes |
| Tuple destructuring and multiple returns | Partial ([nested assignments and multiple returns](reference/concepts/tuple-assignment.md) with `int`, `float`, `bool`, and `string` leaves; string return shapes support forwarding and caller-supplied storage; owned-resource and view leaves pending) | Manual structs | Yes (multiple returns) | Yes | Yes (tuples) | Yes |
| Extension functions | Partial (built-in receiver syntax: parenthesis-free zero-argument calls for string parsing, array `.capacity`/`.pop`, buffer `.len`/`.capacity`/`.string`/`.clear`/`.pop`, and numeric `.to_int`/`.to_float`/`.abs`/`.isqrt`/`.sqrt`/`.floor`/`.ceil`/`.round`/`.sin`/`.cos`, plus explicit-argument text `.byte(i)`/`.slice(a, b)`; [user-defined extensions, chaining, and explicit-argument collection receivers planned](features.md#extensions)) | No | Yes (methods) | Yes (methods and extensions) | No | No |
| Standard maps and sets | Yes (`map[K, V]` and `set[K]` with bundled `map` and `set`; `map` provides `new`, `len`, `get`, `set`, `remove`, `contains`, `clear`, `keys`, and `values`; `set` provides `new`, `len`, `add`/`insert`, `remove`, `contains`, `clear`, and insertion-order `items`/`values`/`to_array` snapshots; supported `int`, `bool`, `string`, and fieldless enum keys, equality/hash consistency, copy-on-insert ownership, explicit/automatic arenas, move checks, and shared key diagnostics follow [ADR 0063](internals/decisions/0063-map-key-contract.md), [ADR 0064](internals/decisions/0064-typed-maps.md), and [ADR 0065](internals/decisions/0065-typed-sets.md); no `float` or aggregate keys) | No | Maps; sets via maps | Yes | Yes (maps) | Yes (maps) |
| Source modules and public exports | Yes (local files and qualified bundled imports; bundled libraries declare checked native bindings; no global aliases) | Headers and translation units | Yes | Yes | Yes | Yes |
| Editor checking and language server | Partial (Helio-implemented check-only CLI and diagnostics-only stdio LSP with overlays, module-mode open documents, and a minimal VS Code client; no completion, hover, navigation, formatting, or code actions) | External tooling | Yes (Go tools and gopls) | Yes (rust-analyzer) | Yes (zls) | Yes (language server tooling) |
| Qualified storage and text libraries | Yes (`arena`, `array`, `buffer`, `text`, `map`, `set`, plus pure `hash` and other bundled modules, with concise names such as `arena.new`, `array.push`, `buffer.new`, `text.slice`, `map.set`, `set.add`, and `hash.key`; intrinsic ownership and lifetime checks) | No (global library names) | Yes (packages) | Yes (modules) | Yes (packages) | Yes (packages) |
| Standard streams and file I/O | Yes (`import io;` and qualified calls; no global aliases; trapping and `result[..., io.IoError]` whole-file variants with stable kinds plus host error `code`; recoverable metadata, existence/type queries and directory create/list/rename/remove operations with arena-owned sorted listings; move-only `io.Stream` and scoped streams with guaranteed cleanup and rejected discarded scope results) | Yes | Yes | Yes | Yes | Yes |
| Command-line arguments and exit status | Yes (`import process;` and qualified calls; no global aliases) | Yes | Yes | Yes | Yes | Yes |
| Environment variables | Partial (`process.env(name) -> option[string]` with independent managed copies, empty-value preservation, and `none` for unset/invalid names; requires `process` effect; no mutation and full environment snapshot pending PC3) | `getenv` | Yes (`os.LookupEnv`) | Yes (`std::env`) | Yes (`std.process.getEnvMap`) | Yes (`os.get_env`) |
| Child process execution | Yes (`process.run` with exact `view[string]` arguments, no shell parsing or shell fallback, inherited standard streams/environment/working directory, synchronous wait/reap, exit/signal status, recoverable validation/spawn/exec/wait errors; no capture, stdin piping, timeouts, cancellation, or background children) | Manual `fork`/`exec`/`waitpid` | Yes (`os/exec`) | Yes (`std::process`) | Yes (`std.process.Child`) | Yes (`os/os2` process) |
| Filesystem, time, networking, and serialization APIs | Partial ([lexical path module](reference/concepts/path-library.md), file I/O, [file metadata](reference/types/file-metadata.md), [recoverable whole-file results](reference/types/io-error.md), [recoverable scoped streams](reference/keywords/stream.md), and [recoverable filesystem queries and directory operations](reference/concepts/io-library.md); time, network, and serialization APIs planned) | Partial (standard library) | Yes | Partial (standard library) | Partial | Partial |
| Public C ABI interoperability | Planned | Native | Yes (cgo) | Yes (FFI) | Yes | Yes |
| Built-in concurrency / standard thread APIs | No | No (C99) | Yes | Yes | Yes (threads) | Yes (threads) |
| Official package manager | No | No | Yes | Yes | Yes (build system) | No |

C99 here refers to the ISO language and standard library, not POSIX, compiler
extensions, or third-party packages. Go and Rust can use libraries to provide
additional capabilities such as arenas. Helio's ownership checks apply to
arena-backed values, not a general Rust-style borrow checker. See the
[language reference](reference/README.md) for exact Helio semantics and the
[syntax comparison](syntax-comparison.md) for code examples.


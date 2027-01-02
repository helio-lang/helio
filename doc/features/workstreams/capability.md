# v1.0.0 capability workstream

Part of the [Helio feature checklist](../../features.md).
The [core capability gate](../../../ROADMAP.md#core-capability-gate) requires the
existing growable arrays and buffers, recoverable whole-file and scoped stream
I/O, and path operations, plus these unfinished chunks:

- [x] **S2. Filesystem queries and directory operations.** Added recoverable
      `io.exists`, `io.is_file`, `io.is_directory`, `io.read_dir`,
      `io.create_dir`, `io.create_dir_all`, `io.remove_file`, `io.remove_dir`,
      and `io.rename` with the `filesystem` effect, stable `io.IoError` kinds,
      and sorted explicit-arena `owned[string]` directory listings.
      Verified with focused filesystem/ownership/diagnostic tests, `make test`,
      `make docs-check`, and `make bootstrap-check`.
- [x] **S3. File metadata and richer file errors.** Added recoverable
      `io.metadata` with `io.FileMetadata` (size, low POSIX mode bits, kind
      flags, and millisecond epoch timestamps) and extended `io.IoError` with a
      host error `code` plus stable `cross_device`, `symlink_loop`,
      `invalid_input`, `busy`, `too_many_open_files`, and `file_too_large`
      kinds. Verified with focused metadata/error/effect tests, `make test`,
      `make docs-check`, and `make bootstrap-check`.
- [x] **PR1. Public process execution.** Added checked synchronous
      `process.run(program, arguments)` with exact `view[string]` arguments,
      inherited standard streams/environment/working directory, waited and
      reaped direct-child cleanup, exit/signal status via `process.ProcessStatus`,
      and recoverable validation/spawn/exec/wait errors via
      `process.ProcessError`. Shell parsing and `execvp` shell fallback are
      excluded; compiler-internal `cc` invocation remains the separate SH4
      `host_process_run` bridge. Verified with focused process-run tests,
      `make test`, `make docs-check`, and `make bootstrap-check`.
- [x] **PR2. Environment lookup.** Added `process.env(name) -> option[string]`
      in the bundled `process` module with the `process` effect. Valid names
      return `some(value)` with an independent managed string copy (including
      `some("")` for explicitly empty values); unset variables and invalid
      names (empty, embedded NUL, or `=`) return `none` without trapping. The
      result follows automatic result-text storage and process fallback, and
      public lowering uses `runtime/helio_rt.h` helpers separate from the
      compiler-internal `host_getenv` bridge. Verified with focused
      process-env tests, `make test`, `make docs-check`, and
      `make bootstrap-check`.
- [x] **M1. Map key rules, hashing and ownership.** Defined supported keys
      (`int`, `bool`, `string`, fieldless enums), `==`-consistent deterministic
      hashing, copy-on-insert key ownership, and insertion-ordered iteration in
      [ADR 0063](../../internals/decisions/0063-map-key-contract.md). Added the
      bundled pure `hash` module with `hash.key(value)` for the supported key
      types, type-directed checking/rejection before `cc`, and deterministic
      runtime helpers; maps and sets remain M2/M3. Verified with
      `tests/hash-keys.sh`, the key-hashing example, reference/cookbook
      coverage, `make test`, `make docs-check`, and `make bootstrap-check`.
- [x] **M2. Typed maps.** Added the bundled `map` module with
      `map.new`, `map.len`, `map.get`, `map.set`, `map.remove`,
      `map.contains`, `map.clear`, `map.keys`, and `map.values` over the
      `map[K, V]` move-only arena-backed handle. Supported keys and
      copyable non-scoped values follow the M1 contract; string keys and
      text-bearing values are snapshotted into the map arena, updates keep
      the stored key and position, removals preserve order, and fresh
      key/value snapshots and lookups copy values out independently.
      Verified with `tests/maps.sh`, map examples, reference/cookbook
      coverage, `make test` (676 cases plus seed-subset, placement, model,
      lexer, profile, CLBG, book project, and book diagnostic checks),
      `make docs-check` (163 canonical reference pages), and
      `make bootstrap-check` (676 cases per hosted stage with byte-identical
      compiler C and matching fixture C, diagnostics, and native behavior).
- [x] **M3. Typed sets.** Added the bundled `set` module with `set.new`,
      `set.len`, `set.add` (`set.insert`), `set.remove`, `set.contains`,
      `set.clear`, and insertion-order snapshots through `set.items`
      (`set.values`, `set.to_array`) over the move-only arena-backed `set[K]`
      handle. Sets reuse the M2 `HMap` storage, deterministic hashing,
      equality, copy-on-insert string key ownership, insertion order, and
      shared key diagnostics; automatic/explicit arenas, fresh returns,
      snapshots, moves, and escapes follow the map contract. Verified with
      `tests/sets.sh`, set examples, reference/cookbook coverage, `make test`
      (681 cases), `make docs-check` (175 canonical reference pages), and
      `make bootstrap-check` (681 cases per hosted stage with byte-identical
      compiler C and matching fixture C, diagnostics, and native behavior).
- [ ] **PC3. Environment snapshot after Maps.** Typed maps (M2) and sets (M3)
      are implemented, while the environment snapshot itself remains pending. Intended
      public contract: `process.list_env()` requiring the `process` effect and
      returning a new typed map from environment names to values, captured as
      a point-in-time snapshot at call time. Names and values will be
      independent managed copies, explicitly empty values will be preserved,
      and malformed entries without a valid name will be excluded;
      duplicate-name precedence and iteration order will follow the final map
      contract. This remains a documented pending design and is not
      implemented by PR2, M2, or M3.
- [ ] **S6. Basic TCP networking.** Provide client and server sockets with
      explicit ownership, cleanup, and recoverable errors. S7 protocols remain
      optional for 1.0.
- [ ] **TH1. Safe threads.** Specify and implement thread spawn and join,
      checked transfer and safe sharing of values, failure handling, and
      cleanup. Preserve the existing ownership and lifetime guarantees.

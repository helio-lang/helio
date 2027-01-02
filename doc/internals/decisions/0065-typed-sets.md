# ADR 0065: Typed sets over the map storage model

**Status:** Accepted

## Context

ADR 0063 settled map/set key equality, deterministic hashing, copy-on-insert
ownership, insertion-order iteration, and diagnostics. ADR 0064 implemented
M2 typed maps on the arena-backed `HMap` record with dense ordered key/value
arrays and an open-addressed slot index. M3 must add typed sets without
duplicating or diverging from that key contract, collection lifetime rules,
strict pre-`cc` diagnostics, C99-clean output, or Stage 0–2 bootstrap parity.

## Decision

- Add the bundled `set` module with `set.new`, `set.len`, `set.add`,
  `set.remove`, `set.contains`, `set.clear`, and `set.items`. `set.insert` is
  an equivalent spelling of `set.add`; `set.values` and `set.to_array` are
  equivalent spellings of `set.items`. Calls are positional, module-qualified,
  and effect-free; existing key-expression effects remain unchanged.
- Parse `set[K]` as an owned scoped handle over a private set-core type whose
  element is the fixed key type. Reuse owned-handle placement, move checking,
  escape diagnostics, and fresh caller-storage return rules. Mutating
  operations (`add`, `insert`, `remove`, `clear`) require a live `var` set
  binding; reads and snapshots borrow the handle for the call.
- Validate keys with the exact ADR 0063 key set (`int`, `bool`, `string`,
  fieldless enums, and supported generic parameters) before C generation using
  the shared `map key type must be int, bool, string, or enum, got <type>`
  diagnostic. Reject indexing, array slicing, `array.push`, and direct `for`
  iteration on sets before C generation, and preserve map/set type mismatch
  diagnostics.
- Lower set operations to the M2 `HMap` helpers with a one-word membership
  marker in the value column: `h_map_new(arena, sizeof(int64_t), key_string)`,
  `h_map_set` for `set.add`, and the existing `h_map_contains`,
  `h_map_remove`, `h_map_len`, `h_map_clear`, `h_map_snapshot_alloc`, and key
  accessors. Thin runtime `h_set_*` wrappers expose the same operations over
  `HMap`. No second key table, hash function, equality rule, or ordering path
  is introduced.
- Adding a new key returns `true` and appends it to insertion order; adding an
  existing equal key returns `false`, keeps the original stored key bytes and
  position, and never creates duplicates. Removing deletes the member while
  preserving remaining order; re-adding a removed key appends at the end.
  Clearing resets membership while retaining arena storage for reuse.
- String keys are copied into the set arena only on first insertion and
  queries borrow their key for the call. Snapshots copy members into fresh
  independent `owned[K]` arrays in insertion order, with string bytes copied
  into the snapshot destination arena. `set.items(s, memory)` and the
  equivalent spellings select explicit arena storage; the omitted form uses
  automatic/iteration/result storage.
- Stage 0 remains a bootstrap-only seed and rejects `import set;` outside its
  subset. Hosted Stages 1–2 provide parsing, checking, catalog, and emission
  support; parity covers set programs, emitted C, diagnostics, and runtime
  behavior.

## Consequences

- Helio has typed membership collections sharing the exact map key, equality,
  hash, ownership, and ordering implementation, with no new runtime hashing or
  storage model. Set API spellings `insert`, `values`, and `to_array` mirror
  common set/map vocabulary while `add` and `items` are canonical.
- Sets inherit the current map limitations: no `float` or aggregate keys, no
  heterogeneous keys, no custom hash/equality protocols, no raw entries or
  views, no set algebra operations, and deferred generic scoped returns.
  Environment map snapshots remain pending PC3.
- Programs that do not import `set` see no emission or runtime ABI change; the
  new runtime wrappers are header-only inline functions over `HMap`.

## Verification

`tests/sets.sh`, the set examples (`doc/examples/memory/typed_sets.hlo` and
`doc/examples/memory/set_storage.hlo`), reference/cookbook coverage,
`make test`, `make docs-check`, and `make bootstrap-check` cover supported and
rejected keys, insertion/update/remove/reinsert/clear order, resizing and
collisions, copy-on-insert strings, independent snapshots, automatic/explicit
arena and fresh-return storage, move/escape diagnostics, runtime map-helper
reuse, and Stage 0–2 parity.

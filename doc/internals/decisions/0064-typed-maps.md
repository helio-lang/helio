# ADR 0064: Typed map format, operations, and arena ownership

**Status:** Accepted

## Context

ADR 0063 settled map key equality, deterministic hashing, copy-on-insert
ownership, and insertion-order iteration for M1–M3. M2 must expose typed maps
in Helio without changing the key contract, existing collection lifetime
rules, strict pre-`cc` diagnostics, C99-clean output, or Stage 0–2 compiler
parity. Maps need to support `int`, `bool`, `string`, and fieldless enum keys
with copyable non-scoped values, automatic and explicit arena storage, fresh
returned collections, string snapshots, and move-only handles.

## Decision

- Add the bundled `map` module with nine positional native operations:
  `map.new`, `map.len`, `map.get`, `map.set`, `map.remove`, `map.contains`,
  `map.clear`, `map.keys`, and `map.values`. There are no global aliases and
  no effects; ordinary value/key expression effects remain unchanged.
- Parse `map[K, V]` as an owned scoped handle over a private map-core type.
  Reusing the owned-handle representation gives maps the existing automatic
  and explicit arena placement, move checking, escape diagnostics, and fresh
  caller-storage return rules. Mutating operations require a live `var` map
  binding; read operations borrow the handle for the call.
- Validate keys against the exact ADR 0063 key set before C generation with
  `map key type must be int, bool, string, or enum, got <type>`. Validate
  values as copyable non-scoped value types with `map value type must be a
  non-scoped value type, got <type>`. Reject indexing, array slicing,
  `array.push`, and direct `for` iteration on maps with focused diagnostics.
- Store map state in an arena-backed `HMap` record containing dense ordered
  key and value arrays plus an open-addressed slot index. Keys are normalized
  to signed 64-bit scalars or `HString` values; hashing uses the M1 runtime
  helpers and equality uses language equality, so collisions always compare
  keys. Rehashing never changes dense order. Removal shifts dense entries
  while preserving relative order; reinsertion appends; clearing resets dense
  lengths while retaining arena storage for reuse.
- Copy string keys into the map arena only on new insertion, leaving an
  existing equal key and its position unchanged on update. Generated code
  copies active text leaves in values into the map arena before insertion and
  into the destination arena or result storage for `map.get`, `map.keys`, and
  `map.values`. The maps expose no raw entry pointers. Key/value snapshots are
  independent fresh `owned` arrays in insertion order; optional second arena
  arguments select explicit storage.
- Parser and semantic helpers intern `map[K, V]` from a private map-core type
  and validate keys/values during type construction and specialization.
  `map.new` accepts explicit `[K, V]` call type arguments or infers both types
  from an expected `map[K, V]` context. Generic functions may consume map
  parameters, including generic key/value parameters, but generic scoped
  returns remain deferred under G1.
- Lower operations in hosted `compiler/codegen_c.hlo` to private
  `runtime/helio_rt.h` `HMap` helpers. Stage 0 remains a bootstrap-only seed
  and rejects `import map;` outside its subset; hosted Stage 1–2 parity covers
  map programs, C emission, diagnostics, and runtime behavior.

## Consequences

- Helio has practical typed associative maps with deterministic hashing,
  insertion-order snapshots, copy-on-insert ownership, move safety, and
  explicit or automatic arena storage while keeping the M1 key contract and
  existing collection rules unchanged.
- Maps currently use snapshot iteration instead of direct `for` iteration over
  the handle, do not provide borrow/view parameters or raw entries, and do not
  allow aggregate or `float` keys. Typed sets (M3) can reuse the same
  `HMap` order/equality/hash storage model or wrap the map API; environment map
  snapshots remain pending PC3.
- Adding maps changes no existing emission or runtime ABI for programs that do
  not import `map`; the new runtime helpers are header-only inline functions.

## Verification

`tests/maps.sh`, the map examples, reference/cookbook pages, `make test`,
`make docs-check`, and `make bootstrap-check` cover key/value type rules,
insertion/update/remove/reinsert/clear order, resizing and lookup at load,
copy-on-insert strings and nested text values, independent snapshots,
automatic/explicit/fresh storage, move/escape checks, and C99-clean lowering
across hosted Stages 1–2 with Stage 0 compiler C parity.

# ADR 0063: Map key rules, hashing, and ownership

**Status:** Accepted

## Context

The v1.0 capability gate requires typed maps and sets with documented key
equality, hashing, ownership, and iteration rules (M1–M3). The language has
copyable primitives, fieldless enums, byte strings, lexical arenas, and
move-only owned handles, but no container key contract yet. In particular,
`float` equality includes `NaN`, signed zero, and infinities; aggregates do not
have equality operators; and ownership of string bytes stored in a dynamic
container must be explicit so entries cannot retain borrowed or arena-local
storage. M1 settles those rules and adds only the supporting hashing primitive;
typed map and set containers remain M2 and M3.

## Decision

### Supported key types

Keys are limited to types with stable, finite, copyable value identity and an
existing language equality operation:

- `int`: all signed 64-bit values.
- `bool`: `true` and `false`.
- `string`: immutable byte strings, including empty strings and strings with
  embedded NUL bytes.
- Fieldless `enum` values: equality is same-enum-type, same-case identity.

`float` is not a key type. Its `==` does not define a reflexive equivalence
relation for NaN, signed zeros compare equal, and exposing those rules through
a hash table would either break lookup or require a second equality relation
that differs from language `==`. Arrays, structs, `option`, `result`, `void`,
generic parameters without a supported concrete type, and all scoped or
move-only values (`owned[T]`, `view[T]`, `owned[buffer]`, `arena`,
`arena_owner`, `io.Stream`, and owner structs) are not keys. `hash.key` rejects
unsupported concrete types before C generation with
`map key type must be int, bool, string, or enum, got <type>`.

A map or set has one fixed key type; keys are not heterogeneous and no
implicit conversions occur between key types. Key equality is the language
`==` relation: integer value identity, boolean identity, byte-for-byte string
equality using length and bytes (not locale or Unicode normalization), and
same-enum/same-case equality. A later milestone may add structural equality
for aggregates or explicit key protocols; M1 does not promise them.

### Hashing and equality consistency

The invariant is: if two keys of the same key type compare equal with `==`,
they must produce the same hash. The converse is not required: collisions are
allowed and maps/sets must resolve them with equality checks. Equal strings
hash equally regardless of allocation, slice, or arena origin; embedded NUL
bytes participate as ordinary bytes. Hashes are deterministic across calls,
processes, hosts, compiler stages, and releases; there is no random seed.

M1 adds one bundled native export, `import hash; hash.key(value) -> int`:

- `int` hashes its two's-complement 64-bit representation.
- `bool` hashes 0 for `false` and 1 for `true`.
- A fieldless enum hashes its zero-based declaration ordinal.
- `string` hashes the FNV-1a 64-bit value over its bytes (offset basis
  `14695981039346656037`, prime `1099511628211`).
- Each of those values then passes through the SplitMix64 finalizer: add
  `0x9e3779b97f4a7c15`, xor-shift right by 30 and multiply by
  `0xbf58476d1ce4e5b9`, xor-shift right by 27 and multiply by
  `0x94d049bb133111eb`, then xor-shift right by 31. All arithmetic wraps
  modulo 2^64, and the result is returned as a signed `int` bit pattern. Hash
  values may be negative and must not be treated as an equality test.
- Because key types are fixed per collection, distinct key types may produce
  the same numeric hash without affecting correctness.

`hash.key` is pure, requires no effect annotation, evaluates its one positional
argument once, takes no named arguments, and never traps for a supported key.
The compiler validates the concrete key type and lowers to
`h_hash_key_int` or `h_hash_key_string` in `runtime/helio_rt.h`; no allocation
is performed.

### Ownership and lifetimes

`hash.key` borrows its argument for the call only. It does not move, retain,
or modify the value, and it does not copy string bytes. A temporary or
arena-backed string may therefore be hashed during its lifetime, and its
integer hash result has no lifetime dependency.

For M2/M3 containers:

- Inserted keys are snapshots owned by the collection's backing arena. Scalar
  and enum keys are stored by value; string keys are copied into that arena at
  insertion. A stored key never points into a caller binding, temporary text,
  or another arena. Rebinding or ending the caller's source arena cannot change
  or invalidate stored keys.
- Lookup and removal borrow their query key only while the call runs and
  compare it against stored keys. Updating an existing equal key keeps the
  original stored key (and its position) and replaces only the associated
  value/set membership state; it does not create duplicate entries or replace
  the stored key bytes.
- A map/set is one arena-backed, move-only collection handle. Its storage is
  released in bulk when its owning arena ends, like owned arrays and buffers;
  entries are not individually freed. Independently evictable entries remain
  the separate A1 design question. Allocation uses an explicit arena or
  automatic function/iteration storage, and fresh returned collections use
  caller-supplied storage under the existing collection return rules.
- Values stored by an initial M2 map follow the same copyable, non-scoped
  element rules as owned arrays, including copying active text leaves into the
  collection's backing arena. Owner values, scoped handles, streams, and
  independently destroying entries are excluded. Returning string keys or
  values to callers copies text into ordinary caller/result storage rather
  than returning a pointer into the collection; retained collection access
  must not outlive the collection's arena.
- No borrowed pointer to a stored key/value may survive growth, removal, or
  collection teardown. A later view or reference API must define its own
  borrow contract instead of exposing raw collection storage implicitly.

### Iteration and M2/M3 implications

Maps and sets preserve insertion order for iteration. Insertion appends a new
entry; updating an existing equal key keeps its original position; removal
deletes the entry; reinserting a removed key later appends it at the end.
Hash values, collisions, table layout, and resizing never determine iteration
order. Sets inherit the same order from their backing map entries (inserting
an already-present member keeps its position). This gives deterministic
programs and tests and settles PC3 environment snapshot ordering once M2
exists.

M2 may expose explicit key/value snapshots and/or direct collection iteration,
but either form must yield insertion order and must copy elements out or obey
the I1 read-only borrow rules: mutation or moving during iteration is rejected,
`break`/`continue` clean up correctly, and snapshots are independent fresh
arrays that do not observe later map/set changes. M3 sets reuse the same order
and hash/equality contract through the map implementation. Hash collisions
must always be resolved by key equality, and rehashing must preserve order and
stored keys.

## Consequences

- Programs gain one deterministic, pure key-hashing primitive usable with
  `import hash;`. Unsupported key types are compile-time errors rather than
  runtime surprises, and float-key semantics remain available for explicit
  application-level mapping instead of an inconsistent map equality.
- M2/M3 can implement generic containers over existing copyable values and
  strings, with one documented copy-on-insert ownership rule and one iteration
  order contract. The hash algorithm is fixed and has no randomized seed, so
  emitted programs and tests are reproducible across stages and hosts.
- Supporting `float`, struct/array keys, custom hash/equality protocols, or
  per-entry eviction requires a future accepted design; they are not implicit
  extensions of M1.
- The compiler adds the `hash` bundled module/catalog entry, type-directed
  `hash.key` checking and C99 lowering, and runtime helpers. Stage 0 remains a
  bootstrap-only seed and rejects `import hash;` as outside its subset; hosted
  Stages 1–2 provide the feature. No map or set container is implemented here.

## Verification

Focused `tests/hash-keys.sh` cases cover exact deterministic values for every
supported key kind, equality/hash consistency, embedded NUL strings, generic
specialization, single evaluation, temporary/arena string non-retention, and
compile-time rejection of float, struct, array, option, owned/view/buffer,
arena-owner, and generic-unsupported keys without invoking `cc`. The runnable
example is `doc/examples/basics/key_hashing.hlo`. Verified with focused tests,
`make test`, `make docs-check`, and `make bootstrap-check`.

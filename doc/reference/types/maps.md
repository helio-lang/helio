# Maps

`map[K, V]` is a typed, arena-backed, move-only collection holding unique keys
of fixed type `K` and values of fixed type `V`. Maps preserve insertion order
for snapshots and lookup. Import `map;` before using the [map library](../concepts/map-library.md)
operations.

## Key and value types

Supported key types are `int`, `bool`, `string`, and fieldless `enum` values.
Key equality is ordinary language equality: integer value identity, boolean
identity, byte-for-byte string equality including embedded NUL bytes, and
same-enum/same-case identity. `float`, arrays, structs, tagged values,
`void`, scoped or move-only handles, and generic parameters without a
supported concrete type are rejected before C generation with:

```text
map key type must be int, bool, string, or enum, got <type>
```

Values follow the copyable, non-scoped value rules of owned arrays: primitives,
strings, fixed arrays, ordinary structs, options, results, and enums are
allowed; `void`, arena owners, owner structs, streams, and scoped handles are
rejected with `map value type must be a non-scoped value type, got <type>`.

Both types are fixed per map. There are no implicit conversions between key or
value types.

## Ownership and storage

A map handle is one move-only value. Assigning, passing, or returning it
transfers ownership and leaves the previous binding moved. Built-in map reads
borrow the handle only for the call; mutating operations require a `var`
binding and keep the handle usable.

`map.new()` may use automatic function or iteration storage, while
`map.new(memory)` allocates in the named arena. A function may return a fresh
map in caller storage using the normal fresh-`owned` result rules, or associate
a map with an arena parameter using `in memory`. The checker rejects scoped
values that would outlive their arena.

Keys and values are snapshots owned by the map's backing arena. Scalar and
enum keys are stored by value; string keys are copied into that arena on
insertion. Values with active text leaves are copied into the same arena.
Later rebinding, arena exit, or snapshot mutation cannot change stored entries,
and no raw pointer to map storage is exposed. Updating an existing equal key
keeps the original stored key bytes and entry position. Map snapshots and
`map.get` copy values out into independent ordinary or result storage.

Hash values and hash collisions never determine iteration order; equality
always resolves collisions. Rehashing preserves entry order and stored keys.

## Iteration order

Maps iterate in insertion order through `map.keys` and `map.values` snapshots:
inserting appends a new entry; updating an existing equal key keeps its original
position; removing deletes the entry and preserves the order of the rest;
reinserting a removed key appends it at the end; `map.clear` removes every
entry. Each snapshot is an independent fresh `owned` array, so later map
changes do not affect it. Use ordinary direct array iteration over a snapshot:

```helio
import map;
import io;

@uses console
func main() {
    var labels: map[int, string] = map.new();
    map.set(labels, 2, "two");
    map.set(labels, 1, "one");
    for key in map.keys(labels) { io.println(key); }
    for value in map.values(labels) { io.println(value); }
}
```

This prints `2`, `1`, `two`, `one`. Direct iteration over a map handle itself
and map indexing (`m[key]`) are not supported; use the snapshots and
`map.get`.

## Limitations

Maps do not support `float` or aggregate keys, heterogeneous keys, custom
hash/equality protocols, raw entries, map views/reference parameters, or
independently evictable entries. Generic scoped returns such as a generic
function returning `map[K, V]` remain part of the deferred generic scoped
return work. Typed [sets](sets.md) reuse the same key and storage contract, and
environment map snapshots (PC3) remain pending. See
[ADR 0063](../../internals/decisions/0063-map-key-contract.md),
[ADR 0064](../../internals/decisions/0064-typed-maps.md), and
[map library](../concepts/map-library.md).

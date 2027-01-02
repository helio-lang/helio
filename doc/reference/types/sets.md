# Sets

`set[K]` is a typed, arena-backed, move-only collection holding unique keys
of fixed type `K` in insertion order. Sets reuse the [map key contract](../../internals/decisions/0063-map-key-contract.md)
and the typed map storage model: importing `set;` exposes the
[set library](../concepts/set-library.md) operations, and members are
inspected or exported as ordered `owned[K]` snapshots.

## Key types

Supported key types are `int`, `bool`, `string`, and fieldless `enum` values.
Key equality is ordinary language equality: integer value identity, boolean
identity, byte-for-byte string equality including embedded NUL bytes, and
same-enum/same-case identity. `float`, arrays, structs, tagged values, `void`,
scoped or move-only handles, and generic parameters without a supported
concrete type are rejected before C generation with the shared key diagnostic:

```text
map key type must be int, bool, string, or enum, got <type>
```

A set has one fixed key type; keys are not heterogeneous and there are no
implicit conversions between key types. Hashing follows deterministic
[`hash.key`](../builtins/hash-key.md): equal keys of the same type always hash
equally, collisions are resolved by equality, and hash values never determine
iteration order.

## Ownership and storage

A set handle is one move-only value. Assigning, passing, or returning it
transfers ownership and leaves the previous binding moved. Built-in reads
borrow the handle only for the call; mutating operations require a `var`
binding and keep the handle usable.

`set.new()` may use automatic function or iteration storage, while
`set.new(memory)` allocates in the named arena. A function may return a fresh
set in caller storage using the normal fresh-`owned` result rules, or associate
a set with an arena parameter using `in memory`. The checker rejects scoped
values that would outlive their arena.

Inserted keys are snapshots owned by the set's backing arena. Scalar and enum
keys are stored by value; string keys are copied into that arena on insertion.
Later rebinding, arena exit, or snapshot mutation cannot change stored members,
and no raw pointer to set storage is exposed. Adding an existing equal member
keeps the original stored key and its position and returns `false`. Snapshot
outputs copy keys out into independent ordinary, explicit-arena, or returned
storage.

## Iteration order

Sets iterate in insertion order through `set.items` (also available as
`set.values` and `set.to_array`): adding a new member appends it; adding a
present member keeps its original position; removing a member deletes it and
preserves the order of the rest; re-adding a removed member appends it at the
end; `set.clear` removes every member. Each snapshot is an independent fresh
`owned` array, so later set changes do not affect it. Use ordinary direct
array iteration over a snapshot:

```helio
import set;
import io;

@uses console
func main() {
    var names: set[string] = set.new();
    set.add(names, "Ada");
    set.add(names, "Lin");
    set.add(names, "Ada");
    io.println(set.len(names));
    for name in set.items(names) { io.println(name); }
    io.println(set.contains(names, "Lin"));
}
```

This prints `2`, `Ada`, `Lin`, `true`. Direct iteration over a set handle
itself and indexing (`s[key]`) are not supported; use the snapshots and
`set.contains`.

## Limitations

Sets do not support `float` or aggregate keys, heterogeneous keys, custom
hash/equality protocols, raw entries, views, or set algebra operations such as
union and intersection. Generic scoped returns such as a generic function
returning `set[K]` remain part of the deferred generic scoped return work.
Environment map snapshots (PC3) remain pending. See
[ADR 0063](../../internals/decisions/0063-map-key-contract.md),
[ADR 0064](../../internals/decisions/0064-typed-maps.md),
[ADR 0065](../../internals/decisions/0065-typed-sets.md), and the
[set library](../concepts/set-library.md).

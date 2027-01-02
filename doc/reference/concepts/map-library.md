# Map library

`import map;` exposes the operations for the typed [`map[K, V]`](../types/maps.md)
collection. Calls use the module-qualified names `map.new`, `map.len`,
`map.get`, `map.set`, `map.remove`, `map.contains`, `map.clear`, `map.keys`,
and `map.values`. There are no global aliases and no effects: importing and
calling `map` requires no `@uses` annotation.

```helio
import map;
import io;

@uses console
func main() {
    var ages: map[string, int] = map.new();
    map.set(ages, "Ada", 36);
    map.set(ages, "Lin", 41);
    map.set(ages, "Ada", 37);
    io.println(map.len(ages));
    match map.get(ages, "Ada") {
        some(age) { io.println(age); }
        none { io.println(-1); }
    }
    for name in map.keys(ages) { io.println(name); }
}
```

This prints `2`, `37`, `Ada`, `Lin`. Keys are limited to `int`, `bool`,
`string`, and fieldless `enum` values; values are copyable, non-scoped value
types. Equal keys always compare through language `==` and hash consistently
through the [hash contract](../builtins/hash-key.md) and
[ADR 0063](../../internals/decisions/0063-map-key-contract.md). Unsupported
key and value types are compile-time errors before C generation.

## Creating and storing maps

- [`map.new`](../builtins/map-new.md) creates an empty map using automatic
  storage, or `map.new[K, V]()` / `map.new(memory)` when an explicit type or
  arena is required.
- [`map.set`](../builtins/map-set.md) requires a `var` map, inserts or updates
  one entry, and returns `true` for a new key or `false` for an update.
- [`map.get`](../builtins/map-get.md) returns `option[V]` and copies the
  matched value out into ordinary/result storage.
- [`map.contains`](../builtins/map-contains.md), [`map.remove`](../builtins/map-remove.md),
  [`map.clear`](../builtins/map-clear.md), and [`map.len`](../builtins/map-len.md)
  query or update membership, size, and entries.
- [`map.keys`](../builtins/map-keys.md) and [`map.values`](../builtins/map-values.md)
  return fresh `owned` array snapshots in insertion order. Both accept an
  optional explicit arena argument.

A map handle is move-only and arena-backed. Reads borrow it for the call;
mutations require a `var` binding and copy string keys and text-bearing values
into the map arena on insertion. Updates preserve the original stored key and
position. Removals preserve the order of remaining entries, and reinserting a
removed key appends it at the end. Snapshots are independent of later map
changes and use the normal automatic, explicit-arena, or fresh-return rules of
owned arrays. No raw entry pointers are exposed.

There are no map effects beyond the effects of the program's own key/value
expressions. See the [maps type reference](../types/maps.md) for the complete
ownership, equality, iteration, and diagnostic contract, and
[typed maps](../../examples/memory/typed_maps.hlo) for a runnable example.

# Set library

`import set;` exposes the operations for the typed [`set[K]`](../types/sets.md)
collection. Calls use the module-qualified names `set.new`, `set.len`,
`set.add`, `set.remove`, `set.contains`, `set.clear`, and `set.items`; the
spellings `set.insert`, `set.values`, and `set.to_array` provide equivalent
alternatives for adding and snapshotting members. There are no global aliases
and no effects: importing and calling `set` requires no `@uses` annotation.

```helio
import set;
import io;

@uses console
func main() {
    var names: set[string] = set.new();
    io.println(set.add(names, "Ada"));
    io.println(set.add(names, "Lin"));
    io.println(set.add(names, "Ada"));
    io.println(set.remove(names, "Lin"));
    io.println(set.len(names));
    for name in set.items(names) { io.println(name); }
}
```

This prints `true`, `true`, `false`, `true`, `1`, `Ada`. Keys are limited to
`int`, `bool`, `string`, and fieldless `enum` values. Equal keys always compare
through language `==` and hash consistently through the
[hash contract](../builtins/hash-key.md) and
[ADR 0063](../../internals/decisions/0063-map-key-contract.md). Unsupported
key types are compile-time errors before C generation.

## Creating and storing sets

- [`set.new`](../builtins/set-new.md) creates an empty set using automatic
  storage, or `set.new[K]()` / `set.new(memory)` when an explicit type or
  arena is required.
- [`set.add`](../builtins/set-add.md) requires a `var` set, inserts one member,
  and returns `true` for a new key or `false` when it was already present.
  [`set.insert`](../builtins/set-insert.md) is an equivalent spelling.
- [`set.contains`](../builtins/set-contains.md),
  [`set.remove`](../builtins/set-remove.md),
  [`set.clear`](../builtins/set-clear.md), and
  [`set.len`](../builtins/set-len.md) query or update membership and size.
- [`set.items`](../builtins/set-items.md) returns a fresh `owned[K]` snapshot
  in insertion order with an optional explicit arena argument.
  [`set.values`](../builtins/set-values.md) and
  [`set.to_array`](../builtins/set-to-array.md) are equivalent spellings.

A set handle is move-only and arena-backed. Reads borrow it for the call;
mutations require a `var` binding and copy string keys into the set arena on
insertion. Adding an existing key preserves the original stored key and
position. Removals preserve the order of remaining members, and re-adding a
removed key appends it at the end. Snapshots are independent of later set
changes and use the normal automatic, explicit-arena, or fresh-return rules of
owned arrays. No raw entry pointers are exposed.

There are no set effects beyond the effects of the program's own key
expressions. See the [sets type reference](../types/sets.md) for the complete
ownership, equality, iteration, and diagnostic contract, and
[typed sets](../../examples/memory/typed_sets.hlo) for a runnable example.

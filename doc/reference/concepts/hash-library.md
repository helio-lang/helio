# Hash library

`import hash;` exposes deterministic key hashing through
[`hash.key`](../builtins/hash-key.md). It is the supporting key-hashing
primitive for typed [`map[K, V]`](../types/maps.md) and
[`set[K]`](../types/sets.md) collections. There are no global aliases and no effects: importing
and calling `hash` requires no `@uses` annotation.

```helio
import hash;
import io;

enum Mode { read, write }

@uses console
func main() {
    io.println(hash.key(42) == hash.key(21 + 21));
    io.println(hash.key("ab") == hash.key("a" + "b"));
    io.println(hash.key(Mode.write) == hash.key(Mode.write));
}
```

This prints `true` three times.

Supported key types are `int`, `bool`, `string`, and fieldless `enum` values.
`float`, arrays, structs, tagged values, and all scoped or move-only values are
rejected before C generation. Equal keys of the same type always produce the
same deterministic hash; different keys may collide, and distinct key types
may share a numeric hash. The value is a signed 64-bit `int` bit pattern, may
be negative, and is not an equality test. See [hash.key](../builtins/hash-key.md)
for the exact algorithm, ownership, and diagnostics; the map/set design
contract is recorded in [ADR 0063](../../internals/decisions/0063-map-key-contract.md),
typed maps are documented in the [map library](map-library.md), and typed
sets in the [set library](set-library.md).

[Complete example](../../examples/basics/key_hashing.hlo).

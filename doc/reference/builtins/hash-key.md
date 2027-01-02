# `hash.key`

`hash.key(value: T) -> int`

Use `import hash;` and the qualified call. It computes a deterministic 64-bit
hash for a supported map key type: `int`, `bool`, `string`, or a fieldless
`enum`. One positional argument is required; named arguments, missing or extra
arguments, and unsupported key types are rejected before C generation with a
source span and caret. `hash.key` is pure and needs no effect annotation.

## Equality and hashing contract

Hash equality is consistent with language `==`: if `a == b` for keys of the
same type, then `hash.key(a) == hash.key(b)`. The converse does not hold;
collisions are expected and maps/sets must compare keys with equality. Equal
strings hash equally regardless of allocation, slicing, or arena origin, and
embedded NUL bytes are ordinary bytes. Strings are compared as exact bytes
(length and content), without case folding or Unicode normalization.

`float` is not a key type: `NaN != NaN` and `-0.0 == 0.0` make IEEE equality
inconsistent with ordinary hashing without a separate total equality. Arrays,
structs, `option`, `result`, `void`, and scoped or move-only handles are also
rejected with `map key type must be int, bool, string, or enum, got <type>`.

## Deterministic algorithm

Hashes are identical across calls, processes, hosts, compiler stages, and
releases; there is no randomized seed. All arithmetic wraps modulo 2^64.

- `int`: the signed 64-bit two's-complement bit pattern.
- `bool`: `0` for `false`, `1` for `true`.
- Fieldless enum: the zero-based case declaration ordinal.
- `string`: FNV-1a over all bytes, starting at `14695981039346656037` and
  multiplying by `1099511628211` after xor-ing each byte.

The value from any of those steps then passes through the SplitMix64 finalizer:
add `0x9e3779b97f4a7c15`, xor with itself shifted right 30 and multiply by
`0xbf58476d1ce4e5b9`, xor with itself shifted right 27 and multiply by
`0x94d049bb133111eb`, then xor with itself shifted right 31. The final bits are
returned as signed `int`, so hashes may be negative. Distinct key types may
produce the same numeric hash because a collection has one fixed key type.

## Ownership and evaluation

The argument is evaluated once and borrowed for the call. `hash.key` does not
move, mutate, or retain it, does not copy string bytes, and allocates nothing.
Temporary and arena-backed strings can be hashed during their lifetime; the
plain `int` result has no lifetime dependency. For maps and sets, inserted keys
will be copied into container-owned storage, while lookups borrow their query
key only for the call.

## Example

This prints `true`, `true`, `true`, and then the `int` hash of `42`.

```helio
import hash;
import io;

enum Mode { read, write }

@uses console
func main() {
    io.println(hash.key(42) == hash.key(21 + 21));
    io.println(hash.key("a\0b") == hash.key("a\0b"));
    io.println(hash.key(Mode.write) == hash.key(Mode.write));
    io.println(hash.key(42));
}
```

[Complete example](../../examples/basics/key_hashing.hlo)
[Hash library](../concepts/hash-library.md)

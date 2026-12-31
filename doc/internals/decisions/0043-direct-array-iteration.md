# ADR 0043: Direct array iteration with read-only borrows

**Status:** Accepted

## Context

Range loops could iterate arrays only by index, repeating `0..values.len` and
manual indexing for every collection read. Owned arrays and views need the same
convenient loop without weakening move checking, read-only view rules, or
single evaluation. Noncopyable element types must never be moved or duplicated
by an iteration binding.

## Decision

`for value in collection { ... }` iterates fixed-size arrays, `owned[T]`
arrays, and `view[T]` in index order. The collection expression evaluates
exactly once before the first iteration; empty collections run zero times. The
loop binding is immutable and scoped to one iteration. Existing condition and
range loops are unchanged, and `break`/`continue` work in all loop forms.

A named fixed or owned collection is borrowed read-only for the loop body.
A direct slice collection expression, such as `for value in array.slice(xs)`,
traces through the slice to its named owned or fixed source and borrows that
owner for the loop body as well. Mutation or moves of that collection or owner
while borrowed are rejected with the existing borrow-conflict diagnostics;
multiple read-only iterations and slices of the same collection are allowed.
Iterating an owned array does not move it, so the owner remains usable after
the loop. A named view alias remains an independent read-only copyable window;
writes through a separate owner stay governed by the existing view rules.

Iteration never moves an element out of a collection. Current array element
types are restricted to copyable values, so each iteration binds an immutable
copy. Collections with noncopyable element types are rejected before C
generation rather than copied or moved. Buffers are not iterable arrays.

## Implementation

Both parsers parse `for name in Expr` and select range when `..` follows the
first expression, otherwise collection iteration. Both checkers validate the
collection and element types, bind the immutable element symbol, and hold the
same read-only borrow state used for explicit slice arguments. Borrow tracing
follows the first source of an `array.slice` call recursively, so direct
slices and nested slices borrow the named source while named view aliases do
not. C lowering
freezes the collection once, emits an indexed loop, reads fixed elements from
`.items` or owned/view elements through `h_view_read`, and reuses per-iteration
arena cleanup. Owned/view text elements copy active bytes through the existing
storage planner; fixed array text demand stays in the collection's enclosing
scope.

## Consequences

Indexed loops remain available when the index is needed. The canonical contract
is [`for`](../../reference/keywords/for.md), with examples in the
[Helio Book](../../cookbook/03-functions-and-data.md#visit-each-element-directly).

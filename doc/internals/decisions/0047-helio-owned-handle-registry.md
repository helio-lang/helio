# ADR 0047: Helio-owned validated handle registry

**Status:** Accepted; supersedes the request-local bridge handle-table clause of
[ADR 0045](0045-validated-record-handles.md) and the C-owned handle-table
storage arrangement in [ADR 0046](0046-helio-owned-graph-arena.md). Record
layout, construction/mutation, and traversal ownership remain open SH1 work.

## Context

ADR 0046 moved the request graph and C handle-table entries into a Helio-owned
arena, but the handle table itself, its lookup rules, and per-record
`check_handle` caches still lived in C. That left compiler record identity state
split between C structs and Helio allocation storage, and repeated checker
accesses required mutating C records solely to remember issued handle tokens.

## Decision

Move the typed handle table and its validation into `compiler/model.hlo`:

- `model_handles_create`, `model_handles_grow`, `model_handles_capacity`,
  `model_handles_register`, and `model_handles_lookup` own generation-tagged
  handle allocation, deduplication by `(kind, record)`, growth, and validation.
  Table metadata, entries, and the open-addressed lookup index live in a
  Helio-owned `owned[int]` array in the request graph arena.
- C stores only borrowed `HView` descriptors for the active graph and handle
  table, plus a trivial request-session nonce passed into Helio table creation.
  The C `RecordHandles` structs, parser/checker handle tables, and
  `Node`/`Type`/`Field`/`Symbol` `check_handle` caches are removed.
- `host_handle`/`host_record` in `stage0/common.c` translate between C record
  pointers and Helio table operations. Helio validates generation, index, and
  kind before C dereferences any record, returning distinct internal failures
  for stale/invalid and wrong-kind identities. Zero optional references stay
  null; required accessors reject zero before lookup.
- The table deduplicates repeated handles for the same record and kind, so
  removing per-record C caches does not grow the table on every checker access.

This resolves the handle-registry part of SH1. C structs in `stage0/helio.h`
are still the authoritative field layout and construction/mutation code, and C
checker/codegen traversal still translates handles to C record pointers. Those
remain the next SH1 slice and are coupled to the SH2–SH4 traversal move.

## Consequences

- Compiler handle generation, storage, deduplication, and validation are owned
  and tested in Helio; C records no longer carry bridge handle caches.
- `tests/model.sh` links the generated `compiler/model.hlo` implementation into
  the C bridge test, so malformed identities are exercised against the real
  Helio validation code rather than C stubs.
- Handle validation still protects data whose field layout and mutation remain
  in C. SH1 stays unchecked until those records and graph collections become
  Helio-authoritative.

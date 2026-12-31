# ADR 0046: Helio-owned request graph arena across compiler callbacks

**Status:** Accepted; supersedes the persistent request-storage clause of
[ADR 0045](0045-validated-record-handles.md); handle-table ownership moves to
[ADR 0047](0047-helio-owned-handle-registry.md). C record layout/field
authority and the remaining SH1 work stay open.

## Context

ADR 0045 exposed a concrete SH1 blocker: there was no persistent Helio-owned
state available across the C-to-Helio frontend and checker callbacks. C
allocated `Program`, AST/type/field/function/symbol/module records, and the
bridge handle table through `h_allocate`, so the request graph lived in C's
process-lifetime allocation list. A graph created by a Helio callback could
not remain available to the next callback or to C checker/codegen traversal.

## Decision

Give each hosted compilation request one Helio-owned graph arena and route
record storage through Helio model code:

- `compiler/model.hlo` provides three internal lifecycle functions:
  `model_arena_create() -> arena_owner`, `model_arena_release(owner)` (the
  parameter consumes ownership and destroys the arena at function exit), and
  `model_graph_alloc(m: arena, bytes: int) -> owned[int] in m` (zero-initialized
  storage using `array.alloc`).
- The hosted C frontend opens one graph session around the complete
  parse/check/emit or check request, across `h_f_parse_source`,
  `h_f_check_entry`, `h_f_check_defaults`, `h_f_check_function`, and C
  traversal. `helio_emit_source` and `helio_check` own the session boundary and
  close it on both normal and trapped-error paths after diagnostics/sources are
  collected.
- C stores only a borrowed `HArena *` cursor for the active request.
  `allocate()` routes record and `Program`-root allocation through the generated
  `h_f_model_graph_alloc` Helio function while a graph session is active; the
  `Program` root is no longer a C stack or `calloc` object in hosted builds.
  Handle-table entries grow in the same graph arena, so record and bridge
  metadata share the request lifetime. Non-hosted Stage 0 keeps its compact
  allocator unchanged.
- Graph sessions reject nesting, invalid close handles, and stale handle
  generations before any record dereference. `tests/handles.c` covers the
  malformed-session cases; `tests/model.sh` covers the Helio model lifecycle
  and a malformed source diagnostic through the hosted graph.

Record layouts, field construction/mutation, pointer links, and graph traversal
remain in C until SH1's remaining storage migration lands.

## Consequences

- The request graph and bridge handle storage now share a Helio-owned lifetime
  that spans separate frontend/checker callbacks and is released with the
  request arena.
- Hosted and seed allocation paths differ only in storage ownership; generated
  C output and Stage 0–2 parity stay unchanged.
- SH1 remains unchecked. Concrete remaining work is to make Helio records
  authoritative for field layout and construction/mutation, replace C pointer
  fields and graph accessors, and move dependent checker/codegen traversal
  (SH2–SH4) together. No module-level mutable Helio state or record/pointer
  callback ABI has been added yet, so C still translates bridge handles to C
  record pointers.

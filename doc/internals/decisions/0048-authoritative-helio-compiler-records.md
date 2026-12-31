# ADR 0048: Authoritative Helio-owned compiler records

**Status:** Accepted; supersedes the remaining record-layout, record-storage,
and record-mutation clauses of [ADR 0044](0044-compiler-model-records.md),
[ADR 0045](0045-validated-record-handles.md),
[ADR 0046](0046-helio-owned-graph-arena.md), and
[ADR 0047](0047-helio-owned-handle-registry.md). Completes SH1.

## Context

ADR 0046 gave each hosted compilation request a Helio-owned arena and ADR 0047
moved the typed handle registry into Helio, but C records in `stage0/helio.h`
still owned field layout, pointer links, construction/mutation, and the
`Program` collections. That left Helio code and C bridge helpers operating on
two different record representations.

## Decision

Make `compiler/model.hlo` authoritative for the hosted compiler data model:

- Records are variable-width rows in one Helio-owned `owned[int]` graph array.
  A layout table initialized by `model_graph_create` maps `(record kind, field
  key)` to row slots, defines row strides, and rejects fields that do not
  belong to a record kind. The graph grows by copying Helio-owned storage.
- Strings live in a Helio-owned `owned[string]` table with a count in the
  graph header; C reads borrowed `HString` descriptors directly from that
  table through the graph capability instead of copying strings on every field
  read. Span fields store their text plus source, start, width, line, and
  column in the graph; C receives a transient `Span` view.
- Helio functions own record allocation, field reads and writes, array field
  slots, span and string storage, argument links, record copies, graph growth,
  string-table growth, and the handle registry. `Program` and `Source` are
  model records too, so types, functions, modules, imports, entry, generic
  parameters, primitives, and parser/checker collections are Helio-owned.
- Hosted C has no record field layouts: `stage0/helio.h` declares opaque record
  types and generated `record_get_*`/`record_set_*` accessors. C holds only
  borrowed graph/string/handle `HView` capabilities for the active request and
  calls Helio model functions; handle tokens are validated before access.
- The parser, checker, bridge, diagnostics, and codegen traversal access records
  through these accessors. Stage 0's bootstrap seed keeps compact C value
  record structs under `HELIO_HOSTED` exclusion so it can build the Helio
  compiler; Stage 1/2 use the authoritative Helio storage. Bootstrap parity
  proves both representations agree on generated C and behavior.

## Consequences

- Hosted compiler state is Helio-owned; C records, pointer fields, C `Program`
  collections, and per-record handle caches are removed from hosted builds.
- `tests/model.sh` and `tests/handles.c` exercise Helio layout, fields, links,
  spans, strings, arrays, copies, graph/table growth, and malformed-session
  validation through the generated model implementation.
- SH1 is complete. C still retains semantic/layout modifiers, ordered C99
  traversal, and host services, which remain SH2–SH4 and the Stage 0 seed
  compatibility structs remain SH5 work.

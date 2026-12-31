# ADR 0045: Validated compiler record handles and the SH1 storage blocker

**Status:** Accepted; supersedes the direct pointer-identity clause of
[ADR 0044](0044-compiler-model-records.md); request-storage is superseded by
[ADR 0046](0046-helio-owned-graph-arena.md); handle-table ownership and
validation are superseded by [ADR 0047](0047-helio-owned-handle-registry.md)

## Context

ADR 0044 replaced the typed C handle table with integer identities obtained by
casting record addresses to `int64_t`. That removed bridge-side validation:
a zero identity could become a null dereference, a wrong-kind identity could be
reinterpreted as another record layout, and a stale identity from an earlier
parser/checker session could outlive the allocation it named. Because bridge
identities cross from Helio through C, those mistakes are memory-safety bugs in
the compiler rather than recoverable language diagnostics.

Helio model records in `compiler/model.hlo` are usable as value, arena, array,
and generic records, and local frontend values (`ParseNode`, `ParseList`,
`CheckContext`) already live there. Authoritative storage for the AST, type,
symbol, field, function, call-slot, scope, span, and module graph remains in C.

## Decision

Keep the Helio model record definitions, constructors, and generic store, but
use typed, generation-tagged handles when crossing the hosted bridge during the
C-authoritative transition:

- A `RecordHandles` table records each issued handle's record pointer and
  `HandleKind`, and assigns a fresh generation per parser/checker session.
- Optional record references accept zero and return null; required accessors
  reject zero before looking up the table.
- Lookup rejects negative or out-of-range indices, generation mismatches
  (stale identities), and kind mismatches with an internal failure before
  dereferencing anything.
- Checker node/type/field/symbol handles are cached on their C records for the
  lifetime of that request; copied records reset their cached handle.

C remains the authoritative owner of record allocation, mutation, and graph
traversal. SH1 stays incomplete until that ownership moves to Helio.

## Why authoritative Helio storage is blocked today

Moving the graph into Helio is not a single-record substitution under the
current language and bootstrap boundary:

1. **No persistent Helio-owned state across bridge callbacks.** Helio has only
   top-level function and struct declarations, with no mutable module-level
   storage. The hosted frontend is entered from C through separate callbacks
   (`h_f_parse_source`, `h_f_check_entry`, `h_f_check_defaults`,
   `h_f_check_function`) while C checker/codegen code later walks the graph and
   `ModelStore[T]` owns records through a lexical arena/owned array. A graph
   created inside one Helio callback cannot remain available to the next.
2. **No record/pointer callback ABI across the bridge.** The hosted bridge
   passes scalar integers, booleans, and `HString` values. C currently both
   supplies record handles and directly reads C struct pointers, including
   embedded `Span` addresses. Helio cannot return or accept a struct/array
   address for C to traverse, and the language has no function-pointer or
   callback values for C to invoke Helio accessors. C parser/checker/codegen
   accessors would therefore have to be replaced at the same time.
3. **Bootstrap parity ties the seed to the same C graph.** Stage 0 is compiled
   directly from `stage0/seed_parser.c` plus the C support files and must
   produce a Stage 1 compiler that agrees with it. The C support files are
   compiled as separate translation units from the generated Helio unit, so
   they cannot see generated Helio record layouts without duplicating the model
   in C, which would not make Helio authoritative.

Completing SH1 requires the language/bridge capability to retain a mutable
Helio-owned compiler store across callbacks (or moving the callers/accessors
into Helio as part of SH2-SH4), rather than only adding more record shapes.

## Consequences

- Hosted handles once again validate every identity before dereferencing, and
  `tests/handles.c` exercises zero, wrong-kind, invalid-index, and stale-session
  identities without risking memory corruption.
- The bridge temporarily carries request-local handle tables and checker cache
  fields on C records; these are migration scaffolding, not a claim of SH1
  completion.
- `compiler/model.hlo` now provides Helio construction helpers for all model
  records and remains the target representation for the later authoritative
  storage migration.

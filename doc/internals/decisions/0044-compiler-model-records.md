# ADR 0044: Compiler model records in Helio and opaque record identities

**Status:** Accepted; implementation partial (SH1 in progress). The direct
pointer-identity clause below is superseded by
[ADR 0045](0045-validated-record-handles.md).

## Context

Hosted compiler modules in `compiler/*.hlo` previously accessed C records only
through integer entries in the C-owned `check_handles` table, with a
`check_handle` field on each C record. The SH1 milestone moves the AST, type,
symbol, field, function, call-slot, scope, span, and module data model into
Helio using value, arena, array, and generic facilities.

## Decision

Define the compiler data model records in `compiler/model.hlo` as Helio value
records, including a generic arena-owned `ModelStore[T]`. Use these records
for frontend/checker context values that do not require mutable global storage,
and address C-backed records across the hosted bridge by direct opaque integer
identities derived from the record address. Do not maintain a C handle table
or per-record bridge handle state.

C storage remains the authoritative graph owner only as a temporary migration
step. Completing SH1 requires moving authoritative record allocation,
construction, mutation, and collection ownership into Helio and removing the
remaining C record fields and bridge accessors.

## Rationale

Removing the handle table eliminates duplicate bridge-owned record state and
makes handles stable identities independent of bridge allocation order. Helio
record definitions establish a concrete, testable target for the remaining
storage migration without adding new language facilities, while direct
identities preserve Stage 0–2 parity during the incremental move.

## Consequences

The C bridge no longer owns handle table state, and model records are explained
and exercised by Helio code and tests. C still owns AST/type/symbol storage and
its `Program` root, so SH1 stays unchecked in `doc/features.md` until the
Helio records become authoritative. Any further record migration must preserve
bootstrap parity and avoid reintroducing bridge handle tables.

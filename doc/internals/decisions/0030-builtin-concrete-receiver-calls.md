# 0030 — Built-in concrete receiver calls

Accepted. Extends the receiver lookup established in
[0029](0029-qualified-standard-libraries.md) without superseding its qualified
library rules.

Read-only string operations support concrete receiver syntax with explicit
args: `value.byte(index)` and `value.slice(start, end)` resolve to the checked
`text_byte` and `text_slice` natives. Support is intentionally limited to these
read-only text operations. Parenthesis-free calls for them, user-defined
extension declarations, collection receiver APIs, and mutating or consuming
receivers remain separate milestones.

Both the seed parser and the hosted parser represent a receiver call as `N_CALL`
with the member token (`byte` or `slice`) as its span, the receiver expression
as child zero, and explicit arguments linked after it. A `parsing_receiver`
marker distinguishes receiver calls from qualified calls and ordinary field
access. Parsers require an explicit `(` after `.byte`/`.slice`; without it the
tokens remain a field access. They keep `array.slice(...)` and local-module
qualified calls on imported basenames in qualified-call form, and leave
`parse_int`/`parse_float` forms unchanged. Local variables named `io`, `process`,
or `text` can still be string receivers because bundled modules do not export
`byte` or `slice`.

Receiver-first child ordering lets the existing checker bind the receiver to
the target's first parameter and lower the call through the existing checked
native path. No unqualified `byte`, `slice`, `text_byte`, or `text_slice`
function becomes available, and receiver calls require no `text` import. A
local binding named `text` works as a normal string receiver. The shared
checker also resolves `array.slice(...)` against the active lexical scope: when
a local binding named `array` exists and no imported local module owns that
basename, it prepends that binding as the receiver, clears the module qualifier,
and marks the call as a receiver. Without such a binding, `array.slice(...)`
remains the qualified array-library call, preserving qualified calls even when
the bundled `array` module is imported. This lexical rewrite happens before
target resolution in both Stages 0–2, so local `array` receivers retain
receiver-first evaluation, diagnostics, and slice provenance.

Slice provenance follows the receiver expression because slice results borrow
the source string. The hosted checker queries the host-owned receiver marker
through `h_compiler_check_receiver` so receiver `slice` calls retain the same
provenance and destination-storage behavior as qualified `text_slice` calls.
All parsing, diagnostics, C emission and runtime behavior are verified across
Stages 0–2; existing qualified forms remain stable.

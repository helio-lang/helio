# 0029 — Require qualified standard-library calls

Accepted. Supersedes the compatibility-alias portions of
[0026](0026-qualified-io.md), [0027](0027-qualified-process.md), and
[0028](0028-native-bindings.md).

Public runtime operations are exported by `arena`, `array`, `buffer`, `text`,
`io`, and `process`. Keep their existing function names after the module prefix
so that this change only changes lookup. Math calls and constants also require
qualification. Rename numeric conversion calls to `math.to_int` and
`math.to_float`; primitive type and bound syntax remains unchanged.

The installed native registry remains an internal implementation detail.
Unqualified call resolution rejects public intrinsics, even when their module
is imported. Internal compiler bridge calls remain available only to compiler
builds. String parsing receivers are explicitly marked in the AST and retain
their intrinsic resolution without importing `text`.

Imports apply to the file that declares them; transitive imports do not expose
library namespaces to callers. Math records imports per file while loading its
shared implementation once. A local binding named `text` can still use a
zero-argument parsing receiver; `text.parse_int(value)` explicitly selects the
library function.

Bundled native declarations attach exports to modules. Array operations and
relocation have call-dependent types and keep empty registry signatures;
these are markers, not zero-argument public contracts. The intrinsic checker
still owns their arity, type, move, mutation, and lifetime rules. Buffer native
signatures describe explicit storage; automatic-storage overloads and result
provenance remain compiler policy. Neither wrappers nor foreign declarations
may bypass these rules.

`arena` remains a keyword: parsers distinguish `arena.function(...)` from an
arena block by the following dot. The seed now parses qualified calls used in
the compiler and bundled modules. Compiler bundling deduplicates imports at
the start of the combined source. Runtime allocation, lowering, and cleanup
remain unchanged; hosted checking and emission still use the C bridge.

This is an intentional source-breaking migration. All shipped callers, book
recipes, and regression fixtures must use imported qualified names. Stable
builtin reference URLs are retained. Stage 0–2 verification covers native
behavior, errors, generated C, and the compiler fixpoint.

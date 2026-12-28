# 0026 — Expose I/O through a bundled namespace

Accepted. New code imports `io` and uses qualified console and file calls.
The thirteen existing I/O globals remain temporary compatibility aliases,
without warnings or a removal deadline. Process functions remain global.

The bundled `stdlib/io.hlo` documents the runtime-backed exports. Loading the
bundled import attaches the existing intrinsic function records to that module
as public exports. Both spellings resolve to the same records, preserving
primitive printing, native call checking, and caller/iteration text storage.
The module uses the existing loader's duplicate and alias-conflict checks;
there is no wrapper call or new runtime implementation. A local file named
`io.hlo` does not acquire the bundled exports.

The shared C loader and bridge retain symbol storage and host I/O bindings.
The hosted Helio parser, checker, and codegen retain their existing qualified
call policy. The Stage 0 seed parses qualified `io` calls so the migrated
examples and I/O regressions remain in the Stage 0–2 parity corpus. The seed
continues to use global I/O in compiler sources for bootstrap compatibility.

Examples and the book teach qualified calls. Existing intrinsic reference
URLs stay stable and document both spellings. Recoverable I/O errors and
resource-handle redesign are separate changes.

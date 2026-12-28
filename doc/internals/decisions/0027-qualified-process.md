# 0027 — Expose process operations through a bundled namespace

Accepted. Extends [0026](0026-qualified-io.md) by moving the public process API
into `import process;`. New code uses `process.arg_count`, `process.arg_at`,
and `process.exit_code`. The globals remain temporary compatibility aliases
without warnings or a removal deadline. This supersedes 0026's statement that
process functions remain solely global.

The bundled `stdlib/process.hlo` documents three runtime-backed exports. The
shared loader binds the existing intrinsic records as public module members,
using the same helper as `io`. Both spellings retain the same type checks,
argument string storage, bounds traps, and immediate-exit behavior. No wrapper
calls or new runtime operations are introduced. A local file named
`process.hlo` does not acquire these exports.

The hosted Helio parser, checker, and codegen keep their existing qualified-call
policy. C retains the loader, symbol storage, and process runtime services.
The Stage 0 seed accepts qualified process calls so migrated examples and new
regressions participate in Stage 0–2 bootstrap parity. Compiler sources may
continue using the compatibility globals.

Examples, the book, reference pages, and editor highlighting teach the qualified
API. Existing builtin URLs stay stable. Child-process creation, environment
access, and a future deprecation schedule remain separate decisions.

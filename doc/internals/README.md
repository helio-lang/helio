# Helio compiler internals

This section is for compiler contributors. The [language reference](../reference/README.md) is normative for user-visible semantics; the [cookbook](../cookbook/README.md) teaches those semantics; this directory records how the current implementation realizes them. Historical choices live in the [ADR index](decisions/README.md). See the [feature checklist](../features.md) and [roadmap](../../ROADMAP.md) for delivery priorities.

## Map

- [Architecture](compiler-architecture.md): pipeline, stages, and ownership boundaries.
- [Lexer and parser](lexer-and-parser.md): hosted frontend and Helio-owned model accessor bridge.
- [Semantic analysis](semantic-analysis.md) and [type system](type-system.md): checking policy and representations.
- [Memory model](memory-model.md), [C99 code generation](c99-code-generation.md), and [runtime](runtime.md): generated-program implementation.
- [Automatic text implementation](automatic-memory-plan.md) and [Phase 5 collection plan](automatic-collections-plan.md) cover the implementation sequence and test gates.
- [Syntax-only tuple and multiple-return plan](tuple-destructuring-plan.md) records the implemented primitive and text milestones, including text return shapes and caller storage, and remaining resource leaf types.
- [Human ergonomics plan](human-ergonomics-plan.md) records the implemented H1 recoverable-error, revised H2 explicit full-view slices, H3a whole-file I/O, H3b scoped-stream, and P1 nested-match-pattern slices.
- [Function effect contracts](effect-contracts-proposal.md) records the accepted `@uses` and restricted `@provides` design, binding inventory, migration evidence and verification. See [ADR 0057](decisions/0057-compile-time-effect-contracts.md).
- [Nested match patterns](nested-match-patterns-proposal.md) records the implemented recursive one-match form for nested `result` and `option` values.
- [Editor-facing compiler foundation](language-server-compiler-foundation-proposal.md) records the implemented reusable checking boundary, source overlays, and structured diagnostics.
- [Language server and VS Code integration](language-server-vscode-proposal.md) records the implemented diagnostics-first LSP server, stdio transport, and local VS Code client.
- [ADR 0039](decisions/0039-editor-checking-and-language-server.md) records the request-local check trap, single-binary server transport, and diagnostics-only scope; [ADR 0049](decisions/0049-lsp-module-mode.md) adds module-mode checking for open documents; [ADR 0054](decisions/0054-host-services-check-and-lsp-in-helio.md) records the Helio host/check/LSP implementation and narrow runtime bindings.
- [Standard library](standard-library.md), [bootstrap](bootstrap.md), and [testing](testing.md): public bridges and verification.

When modifying a feature, start at its reference page, then trace its parser, checker, codegen/runtime, tests, and bootstrap effect. Keep this implementation documentation descriptive: a behavior change must first have a deliberate language contract and tests.

## Maintenance convention

Update the language reference for semantic or diagnostic contracts; update the cookbook and runnable examples when users need a learning path; update this directory when component boundaries, invariants, or implementation mechanics change. Update `doc/features.md` for support status, editor syntax for lexical/syntax changes, and tests for every behavioral change. Add an ADR for a durable, cross-cutting architectural decision; supersede, rather than rewrite, an accepted ADR when that decision changes.

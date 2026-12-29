# ADR 0032: Human-first language design

**Status:** Accepted as a design principle; no new syntax or API is approved here.

## Context

Helio has strong static checks, recoverable tagged errors, lexical arenas,
move-only ownership, and increasingly automatic storage. The existing backlog
mostly orders compiler and library capabilities. The maintainer's current pain
is the notation and manual steps around ordinary error handling and arena
ownership, especially in simple programs.

## Decision

Helio's primary design goal is to be safe, readable, and enjoyable for human
developers writing real programs. Common tasks should need little ceremony.
Advanced users must retain explicit forms for failure handling, ownership,
storage placement, and resource cleanup.

Judge new features and syntax against representative programs and compiler
diagnostics before delivery. Prefer shortcuts that elaborate to the existing
checked semantics. Do not hide ownership transfers, arena lifetime changes,
or recoverable failures. Keep the current compile-time safety and bootstrap
invariants. Treat readability and ease of writing as release criteria alongside
correctness and capability.

## Consequences

The [human ergonomics plan](../human-ergonomics-plan.md) proposes the next
design slices: concise tagged-result construction, automatic read-only array
borrows, and recoverable file I/O with scoped streams. Their syntax and API
contracts remain open until each slice is accepted and implemented. The
earlier T2-first feature sequence is paused while these slices are evaluated.
Accepted architectural changes need their own ADRs and public reference pages.

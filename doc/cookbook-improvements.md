# Helio Book improvement tracker

This is the working backlog for learning gaps in the [Helio Book](cookbook/README.md).
Use the [reference](reference/README.md) for public contracts and
[features.md](features.md) for implementation plans. This tracker covers teaching,
examples, exercises, and verification of capabilities that exist today.

## How to maintain this tracker

- Keep the IDs stable. Use `Open`, `In progress`, `Done`, or `Deferred` in the
  status column. Record the reason for deferral and any dependencies.
- Before starting, check the implementation, reference, existing lessons and
  examples. Reuse material where it already teaches the same concept.
- When finishing an item, record the lesson/example paths and verification
  command or test result in its evidence field. Mark it done only after the
  learning material and applicable checks pass.
- Add newly discovered gaps with a new ID. Review this tracker when public
  behavior changes and update the capability index in the book.
- Keep proposed language and library features in the implementation backlog.
  Teach current limitations explicitly without presenting proposed syntax as usable.

## Teaching and example backlog

Priority is suggested work order. Independent items can be completed together
when they affect the same chapter.

| ID | Priority | Status | Work | Evidence |
| --- | --- | --- | --- | --- |
| B01 | High | Open | Add a progressive CLI capstone, such as an expense tracker. Combine modules, input validation, results, collections and file I/O. Teach a working subset first, then extend it with exercises and expected outputs. | |
| B02 | High | Open | Expand chapter 03 with a guided example of generic functions over arrays, options, results and structs. Adapt the [nested generics example](examples/functions/generic_nested_types.hlo). | |
| B03 | High | Open | Add a storage decision lesson in chapter 05 showing automatic function/iteration storage, explicit arenas and caller storage. Trace lifetimes, growth and escaping values. Use [fresh collections](examples/memory/fresh-collections.hlo) and [function text](examples/memory/function-text.hlo). | |
| B04 | High | Open | Extend chapter 04 with a streaming record reader that handles malformed input, closes files and reports errors. Include safe scratch-directory commands and explain file traps. | |
| B05 | Medium | Open | Add tuple practice to chapters 01 and 03 covering swaps, nested patterns, wildcards, forwarding and primitive-only limits. | |
| B06 | Medium | Open | Add a batch-processing walkthrough to chapter 05D showing an arena owner moving with its data and when relocation is useful. Explain invalid moves and borrows. | |
| B07 | Medium | Open | Extend chapter 06 with binary search, sorting and basic statistics. Cover empty inputs, duplicates, overflow and floating-point limitations where relevant. | |
| B08 | Medium | Open | Expand chapter 08 into a small multi-file application with public and private APIs. Include a visibility error and a path-resolution exercise. | |
| B09 | Medium | Open | Add a chapter 07 debugging lab with valid programs, deliberately invalid programs and runtime traps. Show actual diagnostics and how to isolate each failure. | |
| B10 | Medium | Open | Teach evaluation order with observable calls, named/default arguments and short-circuit logic. Explain which expressions run and when. | |
| B11 | Medium | Open | Add memory examples for views after growth, strings in collections and aliasing arena parameters. Adapt [collection text](examples/memory/collection-text.hlo) and [multiple arena aliases](examples/memory/multiple-arena-aliases.hlo). | |
| B12 | Medium | Open | Add generic boundary exercises for explicit/default type arguments, scoped returns and ownership. Use [generic defaults](examples/functions/generic_explicit_defaults.hlo) and verified rejection diagnostics. Explain specialization limits without requiring huge examples. | |
| B13 | Medium | Open | Teach shell-based checks for stdout, stderr, exit status and invalid input using a reproducible test script. | |
| B14 | Medium | Open | Add prediction, tracing and worked-solution exercises throughout the book. Introduce programming terms before use and provide hints for beginners. | |
| B15 | Low | Open | Review unlinked examples for useful lessons. Consider named math arguments, numeric conversions and bitwise operations. Link or adapt only where they add teaching value. | |

## Verification and publication backlog

| ID | Priority | Status | Work | Evidence |
| --- | --- | --- | --- | --- |
| V01 | High | Open | Extend recipe verification to multi-file and interactive lessons, including chapter 08. Keep file-writing tests in temporary directories and check expected output and status. | |
| V02 | Medium | Open | Review documentation inventory checks for concepts, types and CLI commands as well as keywords and builtins. Check that links lead to teaching sections. | |
| V03 | Medium | Open | Verify deliberately invalid examples against actual diagnostic messages and locations. Keep these separate from successful recipes. | |
| V04 | Medium | Open | After canonical book changes, check website synchronization and rendered pages. The separate `helio-website` project stages content from the Helio checkout with `scripts/sync-docs.mjs`; validate its build and checks when updating that project. | |

## Completion checklist

For each lesson, explain the goal, prerequisites, behavior and common mistakes.
Include a runnable program, expected output and practice. Standalone `helio`
fences in numbered chapters must be immediately followed by a `text` fence
with exact stdout. Multi-file, interactive and file-writing examples need
complete source, safe commands and observable results.

Run `make docs-check` and `make test` from the Helio repository root. Verify
multi-file and interactive examples explicitly where the suite does not cover
them. Compiler changes also require the existing bootstrap checks.

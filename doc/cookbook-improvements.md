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

### Next immediate work items

- **B34** Build the proposed pure Helio terminal tic-tac-toe game in
  `doc/cookbook/projects/tic-tac-toe/`. Include a README with build and run
  instructions, and verify the gameplay cases in the proposal.
- **B35** Move the cookbook diagnostic fixtures out of
  `doc/cookbook/projects/diagnostics/` to a suitable test-fixture directory.
  Update all lesson, reference, and test paths, including displayed diagnostic
  paths, and verify the checks still pass.

| ID | Priority | Status | Work | Evidence |
| --- | --- | --- | --- | --- |
| B34 | High | Done | Implement [terminal tic-tac-toe](cookbook/projects/tic-tac-toe/PROPOSAL.md) in pure Helio and provide a project README with build and run instructions. | [Game](cookbook/projects/tic-tac-toe/main.hlo), [README](cookbook/projects/tic-tac-toe/README.md), and [cookbook lesson](cookbook/09-expense-tracker.md#try-a-second-project-terminal-tic-tac-toe); scripted row, column, diagonal, draw, invalid, occupied, replay and end-of-input checks in [book projects](../tests/book-projects.sh); `make test` (572 cases) and `make docs-check` passed. |
| B35 | High | Done | Relocate cookbook diagnostic fixtures to a test-fixture directory and update references and expected diagnostic paths. | Moved fixtures to [tests/fixtures/diagnostics](../tests/fixtures/diagnostics/) and updated cookbook, reference, and [diagnostic checks](../tests/book-diagnostics.sh); `sh tests/book-diagnostics.sh`, `make test` (572 cases), and `make docs-check` passed. |
| B01 | High | Done | Add a progressive CLI capstone, such as an expense tracker. Combine modules, input validation, results, collections and file I/O. Teach a working subset first, then extend it with exercises and expected outputs. | [Expense project](cookbook/09-expense-tracker.md); `sh tests/book-projects.sh` passed. |
| B02 | High | Done | Expand chapter 03 with a guided example of generic functions over arrays, options, results and structs. Adapt the [nested generics example](examples/functions/generic_nested_types.hlo). | [Container walkthrough](cookbook/03-functions-and-data.md#follow-a-type-through-containers) and existing [generic struct lesson](cookbook/03-functions-and-data.md#make-a-reusable-value-struct); make test (454 cases), make docs-check passed. |
| B03 | High | Done | Add a storage decision lesson in chapter 05 showing automatic function/iteration storage, explicit arenas and caller storage. Trace lifetimes, growth and escaping values. Use [fresh collections](examples/memory/fresh-collections.hlo) and [function text](examples/memory/function-text.hlo). | [Storage decision lesson](cookbook/05-arenas-and-ownership.md#choose-where-storage-lives); make test (454 cases), make docs-check passed. |
| B04 | High | Done | Extend chapter 04 with a streaming record reader that handles malformed input, closes files and reports errors. Include safe scratch-directory commands and explain file traps. | [Streaming lesson](cookbook/04-b-io.md#validate-a-stream-of-records), [reader](examples/io/record_reader.hlo); project checks passed. |
| B05 | Medium | Done | Add tuple practice to chapters 01 and 03 covering swaps, nested patterns, wildcards, forwarding, and the return-shape limits at that milestone. | [Swap](cookbook/01-basics-and-ergonomics.md#swap-two-values-together), [forwarding](cookbook/03-functions-and-data.md#forward-a-tuple-return). |
| B06 | Medium | Done | Add a batch-processing walkthrough to chapter 05D showing an arena owner moving with its data and when relocation is useful. Explain invalid moves and borrows. | [Batch walkthrough](cookbook/05-d-advanced-arenas.md#process-a-batch-with-its-owner); [dataset](examples/memory/arena-owner-struct.hlo). |
| B07 | Medium | Done | Extend chapter 06 with binary search, sorting and basic statistics. Cover empty inputs, duplicates, overflow and floating-point limitations where relevant. | [Sorting and search](cookbook/06-math-and-algorithms.md#sort-and-search-a-small-list), [statistics](cookbook/06-math-and-algorithms.md#calculate-basic-statistics). |
| B08 | Medium | Done | Expand chapter 08 into a small multi-file application with public and private APIs. Include a visibility error and a path-resolution exercise. | [Application](cookbook/08-local-modules.md#explore-a-multi-file-application); project checks cover visibility and paths. |
| B09 | Medium | Done | Add a chapter 07 debugging lab with valid programs, deliberately invalid programs and runtime traps. Show actual diagnostics and how to isolate each failure. | [Debugging lab](cookbook/07-c99-and-debugging.md#debug-a-type-error-and-a-runtime-trap); diagnostic checks passed. |
| B10 | Medium | Done | Teach evaluation order with observable calls, named/default arguments and short-circuit logic. Explain which expressions run and when. | [Evaluation walkthrough](cookbook/02-control-flow.md#observe-evaluation-order). |
| B11 | Medium | Done | Add memory examples for views after growth, strings in collections and aliasing arena parameters. Adapt [collection text](examples/memory/collection-text.hlo) and [multiple arena aliases](examples/memory/multiple-arena-aliases.hlo). | [View growth and aliases](cookbook/05-arenas-and-ownership.md#observe-a-view-after-growth); [text example](examples/memory/collection-text.hlo). |
| B12 | Medium | Done | Add generic boundary exercises for explicit/default type arguments, scoped returns and ownership. Use [generic defaults](examples/functions/generic_explicit_defaults.hlo) and verified rejection diagnostics. Explain specialization limits without requiring huge examples. | [Generic boundaries](cookbook/03-functions-and-data.md#explore-generic-boundaries); diagnostic checks cover scoped rejection. |
| B13 | Medium | Done | Teach shell-based checks for stdout, stderr, exit status and invalid input using a reproducible test script. | [Shell checks](cookbook/07-c99-and-debugging.md#check-a-program-from-the-shell); project checks passed. |
| B14 | Medium | Done | Add prediction, tracing and worked-solution exercises throughout the book. Introduce programming terms before use and provide hints for beginners. | Prediction and tracing exercises in chapters 00, 01, 02, 04, 06 and 09. |
| B15 | Low | Done | Review unlinked examples for useful lessons. Consider named math arguments, numeric conversions and bitwise operations. Link or adapt only where they add teaching value. | [Named math](cookbook/06-math-and-algorithms.md#choose-integer-helpers-for-exact-whole-numbers), [conversions](examples/basics/numeric_conversions_and_bitwise.hlo), [bitwise lesson](cookbook/01-basics-and-ergonomics.md#combine-flags-with-bitwise-operators). |
| B16 | Medium | Done | Teach lexical path construction and component inspection alongside file I/O. | [Path lesson](cookbook/04-b-io.md#assemble-a-path-before-opening-a-file), [example](examples/io/path_parts.hlo), and edge checks; `make test` and `make docs-check` passed. |
| B17 | Medium | Done | Teach the qualified bundled import form for math and path, with required qualification. | [Math lesson](cookbook/06-math-and-algorithms.md#choose-integer-helpers-for-exact-whole-numbers), [module lesson](cookbook/08-local-modules.md#resolution-and-limits), [math reference](reference/concepts/math-library.md); `make test` (467 cases) and `make bootstrap-check` passed. |
| B18 | Medium | Done | Teach qualified I/O calls and removal of global aliases. | [I/O lesson](cookbook/04-b-io.md#import-the-io-library), first program, runnable examples, and I/O reference; covered by `make test`, `make docs-check`, and bootstrap parity. |
| B19 | Medium | Done | Teach qualified process arguments and exit status with required qualification. | [Process lesson](cookbook/04-b-io.md#pass-arguments-and-return-process-status), argument and exit examples, and process reference; covered by `make test`, `make docs-check`, and bootstrap parity. |
| B20 | Medium | Done | Explain bundled native declarations and their signature checks. | [Module lesson](cookbook/08-local-modules.md#bundled-native-declarations), [native reference](reference/keywords/native.md), and [binding decision](internals/decisions/0028-native-bindings.md). |
| B21 | High | Done | Migrate all lessons to qualified standard libraries, teach storage and text imports, and retain receiver parsing. | [Storage imports](cookbook/05-arenas-and-ownership.md#import-storage-libraries), [text parsing](cookbook/04-a-recoverable-errors.md#parse-text-through-its-library), and library references; `make test` passed 472 cases plus book projects and diagnostics, `make docs-check` passed, and bootstrap parity passed 449 cases per stage. |
| B22 | High | Done | Add a single guide mapping each bundled standard library to its purpose and import syntax. | [Standard library guide](cookbook/08-local-modules.md#choose-and-import-a-standard-library); executable recipe checked by `make test`. |
| B23 | Medium | Done | Teach string leaves in tuple literals and destructuring, including interpolation, swaps, automatic text placement and arena escape diagnostics, while noting the return-shape limit at that milestone. | [Tuple text lesson](cookbook/01-basics-and-ergonomics.md#update-several-variables-at-once), [text tuple example](examples/basics/tuple_text_assignment.hlo), [automatic text note](cookbook/05-arenas-and-ownership.md#print-a-temporary-message); `make test` (482 cases), `make docs-check` and `make bootstrap-check` (457 cases per stage) passed. |
| B24 | Medium | Done | Explain that retained destructured temporary text stays valid beyond its producing loop, function or inner arena by copying into owned collections or using process storage. | [Tuple text lesson](cookbook/01-basics-and-ergonomics.md#update-several-variables-at-once), [temporary text note](cookbook/05-arenas-and-ownership.md#print-a-temporary-message); `make test` (493 cases), `make docs-check` and `make bootstrap-check` (468 cases per stage) passed. |
| B25 | High | Done | Teach context-typed `some`, `none`, `ok`, and `err` constructors, when an expected tagged type is available, the explicit `tag` fallback, and user-function name collisions. | [Contextual constructor lesson](cookbook/04-a-recoverable-errors.md#use-context-typed-constructors), [contextual example](examples/recoverable-errors/contextual_constructors.hlo), and updated [expense parser](cookbook/projects/expenses/amounts.hlo); `make test` (508 cases), `make docs-check`, and `make bootstrap-check` (483 cases per stage) passed. |
| B26 | High | Done | Teach explicit full-view slices with `array.slice(source)` over owned arrays and views, owner reuse, explicit subranges, generic view arguments, actionable rejection of direct owned-to-view call arguments, and same-call move/mutation conflicts while keeping buffers explicit. | [Full-view slice lesson](cookbook/05-b-ownership.md#take-a-full-view-without-moving-the-owner), [full-view slice example](examples/memory/full_view_slices.hlo), and [reference contract](reference/concepts/views.md#full-view-slices); `make test` (544 cases), `make docs-check`, and `make bootstrap-check` (519 cases per stage) passed. |
| B27 | High | Done | Teach recoverable whole-file I/O with `result` returns, the public `io.IoError` fields and kinds, text lifetimes, partial writes, and preserved trapping APIs; include a safe recipe and copy example that reports missing input without trapping. | [Recoverable file lesson](cookbook/04-b-io.md#handle-file-errors-without-trapping), [example](examples/io/recoverable_whole_file.hlo), [error reference](reference/types/io-error.md), and [ADR 0035](internals/decisions/0035-recoverable-whole-file-io.md); `make test` (531 cases), `make docs-check` (121 pages), and `make bootstrap-check` (506 cases per stage) passed. |
| B28 | High | Done | Teach recoverable scoped streams with the typed `io.Stream` handle, `stream read/write/append` blocks, early-return and `?` cleanup, loop exits, explicit typed open/close, close-error precedence, required result consumption, arena independence, and move-only misuse diagnostics. | [Scoped stream lesson](cookbook/04-b-io.md#use-scoped-streams-with-guaranteed-cleanup), [example](examples/io/scoped_streams.hlo), [reference](reference/keywords/stream.md), and [ADR 0037](internals/decisions/0037-recoverable-scoped-streams.md); `tests/streams.sh`, `make test`, `make docs-check`, and `make bootstrap-check` cover it. |
| B29 | High | Done | Teach exhaustive nested `option`/`result` match patterns, non-overlapping arm coverage, payload binding scope and lifetime, and the `result[option[string], io.IoError]` stream case without adding `defer`. | [Nested match lesson](cookbook/04-a-recoverable-errors.md#match-nested-outcomes-in-one-arm-list), [stream lesson](cookbook/04-b-io.md#use-scoped-streams-with-guaranteed-cleanup), [example](examples/recoverable-errors/nested_match_patterns.hlo), [reference](reference/keywords/match.md), and [ADR 0038](internals/decisions/0038-nested-match-patterns.md); `tests/nested-match.sh`, `make test` (553 cases), `make docs-check` (129 pages), and `make bootstrap-check` (528 cases per stage) passed. |
| B30 | High | Done | Teach check-only validation with `helio check`, its exit statuses and shared diagnostics, and how the VS Code extension surfaces compiler diagnostics for open and imported buffers while keeping completion/hover/formatting limitations explicit. | [Check without building](cookbook/07-c99-and-debugging.md#check-a-program-without-building), [VS Code diagnostics](cookbook/07-c99-and-debugging.md#see-diagnostics-in-vs-code), [check reference](reference/cli/check.md), [language server reference](reference/cli/lsp.md), and [extension guide](../editors/vscode-helio/README.md); `tests/check.sh`, `tests/lsp.sh`, `make test` (555 cases), `make docs-check` (131 pages), and `make bootstrap-check` (530 cases per stage) passed. |
| B31 | High | Done | Teach text leaves in multiple return shapes, forwarding, caller-supplied result storage, retained-use process placement, owned-collection copies, and explicit-arena escape limits. | [Return several values](cookbook/03-functions-and-data.md#return-several-values), [forward a tuple return](cookbook/03-functions-and-data.md#forward-a-tuple-return), [text return shapes example](examples/functions/text_return_shapes.hlo), and [tuple reference](reference/concepts/tuple-assignment.md); `make test` (565 cases plus placement and book checks), `make docs-check` (131 reference pages), and `make bootstrap-check` (540 cases per stage) passed. |
| B32 | High | Done | Teach parenthesis-free and empty-parenthesis zero-argument receiver calls across parsing, arrays, buffers, and numeric primitives, including receiver-once evaluation, field precedence, mutability, and no-import built-in rules. | [Call zero-argument receivers](cookbook/04-b-io.md#call-zero-argument-receivers), [buffer receiver note](cookbook/05-c-buffers.md#build-text-incrementally), [array receiver note](cookbook/05-arenas-and-ownership.md#grow-a-typed-array), [math receiver note](cookbook/06-math-and-algorithms.md#choose-integer-helpers-for-exact-whole-numbers), and [zero-argument receiver example](examples/basics/zero_argument_receivers.hlo); `make test`, `make docs-check`, and `make bootstrap-check` passed. |
| B33 | High | Done | Teach concise qualified builtin names and migrate book recipes, indexes, module examples, and receiver explanations to `arena.new`/`destroy`, `array.push`/`pop`/`capacity`, `buffer.*`, and `text.byte`/`slice`, including local `text` binding disambiguation. | [Standard library guide](cookbook/08-local-modules.md#choose-and-import-a-standard-library), [text receivers](cookbook/04-b-io.md#call-text-receivers-with-explicit-arguments), [buffer guide](cookbook/05-c-buffers.md#build-text-incrementally), [builtin index](cookbook/README.md#builtin-index), and [ADR 0042](internals/decisions/0042-unprefixed-qualified-builtin-names.md); `make test` (572 cases), `make docs-check` (131 pages), and `make bootstrap-check` (547 cases per stage) passed. |

## Verification and publication backlog

| ID | Priority | Status | Work | Evidence |
| --- | --- | --- | --- | --- |
| V01 | High | Done | Extend recipe verification to multi-file and interactive lessons, including chapter 08. Keep file-writing tests in temporary directories and check expected output and status. | `sh tests/book-projects.sh` checks interactive streams, modules, paths, visibility and input in a temporary directory; integrated into `make test`. |
| V02 | Medium | Done | Review documentation inventory checks for concepts, types and CLI commands as well as keywords and builtins. Check that links lead to teaching sections. | [Concept and CLI index](cookbook/README.md#where-to-learn-concepts-and-commands); `make docs-check` validates inventory coverage. |
| V03 | Medium | Done | Verify deliberately invalid examples against actual diagnostic messages and locations. Keep these separate from successful recipes. | `sh tests/book-diagnostics.sh` checks messages, locations, carets and statuses; integrated into `make test`. |
| V04 | Medium | Done | After canonical book changes, check website synchronization and rendered pages. The separate `helio-website` project stages content from the Helio checkout with `scripts/sync-docs.mjs`; validate its build and checks when updating that project. | Temporary website sync, build and check passed with 269 pages using the working Helio checkout. |

## Documentation alignment backlog

Track cross-document maintenance here alongside book work. Keep
`doc/features.md` authoritative for implementation priorities.

| ID | Priority | Status | Work | Evidence |
| --- | --- | --- | --- | --- |
| D01 | High | Done | Align `ROADMAP.md` with the current `doc/features.md` iteration tracker. Summarize the suggested cross-track order, include the tuple and multiple-return milestones, distinguish implemented generic functionality from remaining G1 work, and clarify that maps and sets can build on existing generics. Keep detailed priorities in `features.md`. | [Roadmap language direction](../ROADMAP.md#language-and-standard-library-direction) reviewed against the [iteration tracker](features.md#remaining-work-in-priority-order); `make docs-check` passed. |

## Completion checklist

For each lesson, explain the goal, prerequisites, behavior and common mistakes.
Include a runnable program, expected output and practice. Standalone `helio`
fences in numbered chapters must be immediately followed by a `text` fence
with exact stdout. Multi-file, interactive and file-writing examples need
complete source, safe commands and observable results.

Run `make docs-check` and `make test` from the Helio repository root. Verify
multi-file and interactive examples explicitly where the suite does not cover
them. Compiler changes also require the existing bootstrap checks.

# Design candidates

These are unnumbered design candidates. They are deferred for later review
with no delivery commitment and do not change numbered priorities or delivery
order. The active numbered backlog is in the [feature checklist](../features.md).

## Follow-up design candidates

- [ ] **Project packages and hierarchical module namespaces.**
  **Pending design review; no delivery commitment.** Explore a declarative
  `helio.toml` with local path dependencies and project-aware `helio`
  commands. Preserve standalone `.hlo` compilation. Start with source packages,
  whole-program checking and C99 emission, and defer remote fetching, registries,
  binary packages and incremental compilation.

  Imports target modules only. Proposed syntax

  ```helio
  import graphics::ui;
  import geometry::area;
  import terminal::ui as terminal_ui;
  ```

  The last path segment is the default file-local module name, and `as` assigns
  an alternative name. Access public members with `ui.render()`,
  `area.rectangle(5, 4)` or `terminal_ui.render()`. Reject duplicate local
  module names with a diagnostic suggesting an alias. Do not import individual
  functions, types or bindings. Existing bundled and relative imports remain
  supported.

  Review package identity, module path discovery, public API boundaries,
  manifest schema and compatibility with bundled names before implementation.
  Keep aliases independent of type and generated C symbol identity. Resolve
  declared dependencies deterministically, detect cycles, and preserve
  ownership, arena lifetime, effect and trusted-library rules across package
  calls. Share resolution with the language server. Acceptance would include
  collision and alias tests, dependency graph and safety tests, standalone
  compatibility, and hosted bootstrap parity. Coordinate import conflict
  handling with E4.

- [ ] **Implicit storage for snapshot results (`result[owned[T], Error]`).**
  **Not accepted; deferred for later review, with no delivery commitment.**
  Extend `read_dir`-like APIs so the arena argument may be omitted when the
  compiler can infer a safe lexical lifetime for the owned payload and error
  text, while keeping the explicit arena signature and behavior unchanged.
  Reuse automatic storage and cleanup scopes: result bindings, moves through
  `ok`/`err` patterns, and error messages remain valid while the inferred scope
  is live. Escape analysis must reject retaining payloads or error text past
  that scope, and returning the result from a function requires the explicit
  arena/`in` lifetime form (or a future caller-destination contract), not
  implicit promotion. Existing move rules apply to payloads: no copying,
  post-move use, or double cleanup. Start with recoverable snapshot APIs that
  return one owned payload plus a typed error, not mutable handles or streams.
  Trade-offs: less arena boilerplate versus lifetime-inference complexity,
  longer retention until scope exit, and migration guidance for callers that
  return results. Acceptance criteria: local `io.read_dir(path)` use succeeds
  on both success and error paths with readable error text; all escape and
  return cases are rejected before `cc` with span diagnostics; explicit arena
  calls are unchanged; moves and cleanup are verified across loops, matches,
  early exits, and nested scopes; tests and Stage 0–2 parity pass; reference,
  cookbook, example, and capability docs describe the new form.

- [ ] **Require closing explicitly opened resources.**
  **Not accepted; deferred for later review, with no delivery commitment.**
  Prefer compile-time errors when a closable handle acquired from
  `io.open_read`, `io.open_write`, or `io.open_append` (and equivalent future
  APIs) can reach any non-trapping normal exit without consumption by
  `io.stream_close`.
  Flow-sensitive definite-close analysis must prove every control-flow path
  through conditionals, loops, early returns, and `?` propagation closes or
  explicitly transfers the handle. Moving the handle to a new owner transfers
  the obligation; `io.stream_close` consumes it and its typed close result
  must still be bound, matched, returned, or propagated. Preserve scoped
  `stream` blocks unchanged: the compiler still closes them once on every exit
  with existing close-error precedence and result-use rules. Do not add
  implicit close for explicit handles in this slice, because close failures are
  recoverable values and hidden cleanup would obscure precedence and change
  behavior. On failure paths, read/write errors still leave closing required
  before returning the error; failed opens acquire no obligation, and traps or
  process exit sit outside the guarantee. Limit the check to typed handles;
  legacy integer file APIs and foreign resources need separate ownership
  contracts. Trade-offs: fewer resource leaks and missed close errors versus
  conservative diagnostics, explicit ownership-transfer contracts, and code
  churn for conditional acquisition. Acceptance criteria: every unconsumed
  path is rejected with file/line/caret diagnostics; close-on-all-paths,
  explicit transfer, nested scopes, and scoped close-error tests remain
  green; existing scoped cleanup semantics and tests are unchanged; migration
  guidance, reference, cookbook, and capability docs are updated; bootstrap
  and Stage 0–2 parity pass.

## Additional unnumbered candidates

These candidates are also unnumbered and have no delivery commitment. The
checklist records the other active and completed milestones.

- [ ] **Independently evictable arena-backed entries.** `arena.destroy(owner)`
  already closes an owned arena early and rejects reuse of its moved owner.
  Design a container that can hold independently owned entry arenas and release
  one on eviction. Define safe access to an entry's handles and views after
  eviction, including whether access uses scoped borrows or checked stable IDs.
  Keep cleanup correct on removal, replacement, and container teardown.
- [ ] **Function expressions and callable values.** Explore Kotlin-style
  anonymous functions and lambdas that can be assigned, passed, returned, and
  called. Define expression-body syntax, type inference, captures and closure
  storage, especially when captured values own arenas or have scoped lifetimes.
  Specify whether named functions can also be used as values and how calls
  interact with overloads, generics, and C99 lowering.

- [ ] **Proposed (not yet accepted): function-level documentation and VS Code hover.**
  Support adjacent `///` Markdown comments immediately before annotations and
  declarations, with `@param`, `@typeparam`, `@returns`, and `@see` tags. For
  example, in `stdlib/io.hlo`:

  ```helio
  /// Read a file as a string.
  /// @param path filesystem path to read
  /// @returns the file contents
  /// @see write_file
  @provides filesystem
  pub native func read_file(path: string) -> string;
  ```

  `@see` takes plain symbol names, and `@typeparam` remains supported for
  generic declarations.

  Signatures, effects, and lifetimes are derived from declarations, not
  duplicated in doc comments. Keep documentation in a separate index keyed to
  resolved declaration origins rather than names or paths; generic
  instantiations inherit their declaration's documentation. Validate with
  `helio doc check`, offering optional strict public-coverage mode; ordinary
  builds and diagnostics remain unaffected, and Stage 0 must accept or ignore
  these comments compatibly. In a later slice, provide LSP hover from checked
  symbols and request-local overlays using the negotiated position encoding.
  The LSP server advertises `hoverProvider` and answers `textDocument/hover`;
  the existing custom VS Code client registers a VS Code `HoverProvider` that
  forwards `textDocument/hover` requests and renders the server's Markdown,
  handling incomplete edits safely without disrupting diagnostics. Roll out
  parsing/indexing, validation, then hover, with tests
  for tag syntax, declaration-origin identity, generic inheritance, malformed
  comments, incomplete overlays, UTF-16/UTF-8 positions, strict coverage, Stage
  0–2 bootstrap compatibility, and a VS Code extension-host smoke test.

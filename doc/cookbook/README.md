# The Helio Book

Contributors can track proposed lessons and verification work in the
[cookbook improvement plan](../cookbook-improvements.md).

This is the reading path for Helio: begin with a runnable program, learn the
ordinary value language, then add control flow, functions, data, I/O, and
explicitly scoped memory. Each chapter explains the everyday rule first and
links to the reference when you need the complete contract. The
[language reference](../reference/README.md) is authoritative for syntax,
evaluation order, diagnostics, edge cases, and limits; this book deliberately
teaches rather than restating that specification.

Run all commands from the repository root. Each standalone `helio` recipe is
followed by its exact output; `make test` verifies those pairs. Multi-file and
interactive examples link to complete runnable programs.

Find a lesson by [keyword](#keyword-index) or [builtin](#builtin-index), including [parse_int](04-b-io.md#parse-whole-numbers) and [parse_float](04-b-io.md#parse-measurements).

Use the [standard library guide](08-local-modules.md#choose-and-import-a-standard-library)
to find which module to import for each task and how to qualify its calls.

| Part | Chapter | What you will learn |
| --- | --- | --- |
| Start here | [00 · Getting started](00-getting-started.md) | Build, run, build executables, and understand `main`. |
| Core language | [01 · Types, variables, and expressions](01-basics-and-ergonomics.md) | `int`, `float`, `bool`, `string`, `void`, bindings, scopes, operators, and comments. |
| Core language | [02 · Control flow](02-control-flow.md) | Statements, expression-oriented conditionals, conditional and range loops, `break`, and `continue`. |
| Core language | [03 · Functions and value data](03-functions-and-data.md) | Calls, recursion, named/default arguments, bounds-checked arrays, direct array iteration, length specialization, value copies, and structs. |
| Programs | [04A · Recoverable errors](04-a-recoverable-errors.md) | Tagged outcomes, exhaustive matching, and `?` propagation. |
| Programs | [04B · I/O and text parsing](04-b-io.md) | Standard streams, arguments, environment lookup, files, filesystem queries and directory operations, exit status, child process execution, text parsing, and zero-argument receiver calls. |
| Programs | [04C · Function effect contracts](04-c-effect-contracts.md) | `@uses`, `@provides`, multiple effects, wrappers, recursion, generics, and implicit stream effects. |
| Memory | [05A · Collections and automatic storage](05-arenas-and-ownership.md) | Choose storage, grow arrays and manage temporary text. |
| Memory | [05B · Ownership and views](05-b-ownership.md) | Read slices, move handles and return collections safely. |
| Memory | [05C · Byte buffers and text](05-c-buffers.md) | Assemble text and reuse storage. |
| Memory | [05D · Advanced arenas](05-d-advanced-arenas.md) | Relocate allocations and transfer arena owners with their data. |
| Library | [06 · Math and algorithms](06-math-and-algorithms.md) | The math import, numeric rules, and worked algorithms. |
| Tooling | [07 · C99, diagnostics, and bootstrap](07-c99-and-debugging.md) | Generated C, errors, sanitizers, and self-hosting verification. |
| Organization | [08 · Local modules](08-local-modules.md) | Relative imports, public APIs, namespaces, and diagnostics. |
| Project | [09 · Build an expense summary](09-expense-tracker.md) | Combine modules, validation, collections, and streaming input. |
| Game project | [Terminal tic-tac-toe](projects/tic-tac-toe/README.md) | Fixed arrays, input validation, game loops, and replay. |

## Where to learn each type

| Type | Lesson | Reference |
| --- | --- | --- |
| `int`, `float`, `bool`, `string`, `void` | [Primitive types](01-basics-and-ergonomics.md#meet-the-primitive-types) | [Primitive values](../reference/types/primitive-values.md) |
| `[T; N]` | [Fixed-size arrays](03-functions-and-data.md#understand-fixed-size-arrays) | [Arrays](../reference/types/arrays.md) |
| `[T]` parameter | [Accept several fixed lengths](03-functions-and-data.md#accept-several-fixed-lengths) | [Arrays](../reference/types/arrays.md) |
| User-defined structs | [Model a value with a struct](03-functions-and-data.md#model-a-value-with-a-struct) | [Structs](../reference/types/structs.md) |
| Fieldless enums | [Name fixed choices with an enum](03-functions-and-data.md#name-fixed-choices-with-an-enum) | [Enums](../reference/keywords/enum.md) |
| `map[K, V]` | [Store keyed values in a typed map](03-functions-and-data.md#store-keyed-values-in-a-typed-map) | [Maps](../reference/types/maps.md) |
| `set[K]` | [Store unique values in a typed set](03-functions-and-data.md#store-unique-values-in-a-typed-set) | [Sets](../reference/types/sets.md) |
| `option[T]`, `result[T, E]` | [Expected absence or failure](04-a-recoverable-errors.md#represent-an-expected-absence-or-failure) | [Options and results](../reference/types/tagged-types.md) |
| `io.IoError` | [Handle file errors without trapping](04-b-io.md#handle-file-errors-without-trapping) | [I/O errors](../reference/types/io-error.md) |
| `io.FileMetadata` | [Inspect file metadata and richer errors](04-b-io.md#inspect-file-metadata-and-richer-errors) | [File metadata](../reference/types/file-metadata.md) |
| `io.Stream` | [Use scoped streams with guaranteed cleanup](04-b-io.md#use-scoped-streams-with-guaranteed-cleanup) | [Stream handle](../reference/types/io-stream.md) |
| `process.ProcessStatus` | [Run a child process](04-b-io.md#run-a-child-process) | [Process status](../reference/types/process-status.md) |
| `process.ProcessError` | [Run a child process](04-b-io.md#run-a-child-process) | [Process error](../reference/types/process-error.md) |
| `arena`, `owned[T]`, `view[T]` | [Choose between an array, an owned handle, and a view](05-arenas-and-ownership.md#choose-between-an-array-an-owned-handle-and-a-view) | [Scoped handles](../reference/types/scoped-handles.md) |
| `owned[buffer]` | [Build text incrementally](05-c-buffers.md#build-text-incrementally) | [Scoped handles](../reference/types/scoped-handles.md) |
| `arena_owner`, `arena.new`, `arena.destroy` | [Transfer an arena between functions](05-d-advanced-arenas.md#transfer-an-arena-between-functions) | [Arena owners](../reference/types/arena-owner.md) |

## Where to learn each capability

Use this guide alongside the [capability matrix](../language-capability-comparison.md).
Every currently implemented capability (including restricted forms of larger
features) is taught in the linked lessons, with runnable examples or a
complete multi-file or interactive program. The reference defines the exact
contracts; the book shows how to use them.

| Capability | Lesson |
| --- | --- |
| Native compilation and CLI | [Native compilation](00-getting-started.md#what-does-native-compilation-mean), [look behind an executable](07-c99-and-debugging.md#look-behind-a-native-executable) |
| Static typing and local type inference | [Primitive types](01-basics-and-ergonomics.md#meet-the-primitive-types), [static types and inference](01-basics-and-ergonomics.md#static-types-and-inference-are-not-opposites) |
| Tuple assignment and multiple returns (including string leaves, forwarding, and caller storage) | [Update several variables at once](01-basics-and-ergonomics.md#update-several-variables-at-once), [return several values](03-functions-and-data.md#return-several-values) |
| Explicit numeric conversions | [Convert numbers](01-basics-and-ergonomics.md#convert-between-integers-and-floats) |
| Integer bitwise operations and checked shifts | [Combine flags](01-basics-and-ergonomics.md#combine-flags-with-bitwise-operators) |
| Named arguments and defaults | [Self-explanatory calls](03-functions-and-data.md#make-calls-self-explanatory) |
| Expression-oriented conditionals | [Conditionals as expressions](02-control-flow.md#conditionals-as-expressions) |
| Value structs and fixed arrays | [Pass and return arrays](03-functions-and-data.md#pass-and-return-arrays-in-functions), [independent struct copies](03-functions-and-data.md#copies-are-independent-values) |
| Fieldless enums with exhaustive match | [Name fixed choices with an enum](03-functions-and-data.md#name-fixed-choices-with-an-enum) |
| Bounds-checked indexing | [Bounds checking](03-functions-and-data.md#bounds-checking-protects-memory) |
| Direct array iteration | [Visit each element directly](03-functions-and-data.md#visit-each-element-directly), [iterate owned arrays and views](05-b-ownership.md#iterate-owned-arrays-and-views-directly) |
| Length-independent fixed-array parameters | [Accept several fixed lengths](03-functions-and-data.md#accept-several-fixed-lengths) |
| Generic functions, explicit arguments and defaults | [Reuse one function for several types](03-functions-and-data.md#reuse-one-function-for-several-types), [follow a type through containers](03-functions-and-data.md#follow-a-type-through-containers) |
| Generic value structs and type defaults | [Make a reusable value struct](03-functions-and-data.md#make-a-reusable-value-struct) |
| Generic owner transfer and associated scoped handles | [Move an arena with its data](05-d-advanced-arenas.md#move-an-arena-with-its-data) |
| String interpolation and formatting | [Format different kinds of values](01-basics-and-ergonomics.md#format-different-kinds-of-values) |
| Tagged optional and result types | [Choose option or result](04-a-recoverable-errors.md#choose-option-or-result) |
| Context-typed option and result constructors | [Use context-typed constructors](04-a-recoverable-errors.md#use-context-typed-constructors) |
| Exhaustive tagged-value matching | [Choose option or result](04-a-recoverable-errors.md#choose-option-or-result) and [match nested outcomes](04-a-recoverable-errors.md#match-nested-outcomes-in-one-arm-list) |
| Structured failure propagation | [Return failures early](04-a-recoverable-errors.md#return-failures-early-with-) and [propagate a result](04-a-recoverable-errors.md#propagate-a-result-from-one-function-to-another) |
| Garbage collector-free memory management and lexical arenas | [Understand an arena](05-arenas-and-ownership.md#understand-an-arena-before-using-it), [choose where storage lives](05-arenas-and-ownership.md#choose-where-storage-lives) |
| Scoped ownership and move checking | [Moving a handle](05-b-ownership.md#moving-a-handle-does-not-move-the-storage), [lifetime mistakes](05-b-ownership.md#lifetime-mistakes-and-scope-exits) |
| Explicit full-view slices | [Take a full view without moving the owner](05-b-ownership.md#take-a-full-view-without-moving-the-owner) |
| Zero-copy nested arena relocation | [Promote a nested arena](05-d-advanced-arenas.md#promote-a-nested-arena-without-copying) |
| Move-only structs carrying arena-backed data | [Move an arena with its data](05-d-advanced-arenas.md#move-an-arena-with-its-data), [keep the totals and free the readings](05-d-advanced-arenas.md#keep-the-totals-and-free-the-readings) |
| First-class transferable arena owners | [Transfer an arena](05-d-advanced-arenas.md#transfer-an-arena-between-functions) and [move its data](05-d-advanced-arenas.md#move-an-arena-with-its-data) |
| Scoped temporary strings | [Local messages, concatenation and borrowed slices](05-arenas-and-ownership.md#print-a-temporary-message), [caller storage](05-arenas-and-ownership.md#return-a-message-to-the-caller), [iteration storage](05-arenas-and-ownership.md#keep-a-label-after-a-loop), [build short-lived messages in an arena](05-c-buffers.md#build-short-lived-messages-in-an-arena) |
| Automatic local arrays and buffers | [Grow a local collection](05-arenas-and-ownership.md#grow-a-local-collection), [saving text](05-arenas-and-ownership.md#keep-text-from-an-array), [loop storage](05-arenas-and-ownership.md#reclaim-temporary-collections-in-a-loop) |
| Fresh owned results | [Return a fresh array or buffer](05-b-ownership.md#return-a-fresh-array-or-buffer) |
| Runtime-sized typed storage | [Allocate using a runtime size](05-arenas-and-ownership.md#allocate-using-a-size-decided-at-runtime) |
| Source modules and public exports | [Local modules](08-local-modules.md), [export a generic value type](08-local-modules.md#export-a-generic-value-type) |
| Text parsing and validation | [Whole numbers](04-b-io.md#parse-whole-numbers), [measurements](04-b-io.md#parse-measurements), [terminal input](04-b-io.md#read-a-count-from-the-terminal) |
| Byte inspection | [Read and slice bytes](04-b-io.md#inspect-bytes-and-slice-text) |
| Built-in text receiver calls | [Call text receivers with explicit arguments](04-b-io.md#call-text-receivers-with-explicit-arguments) |
| Built-in zero-argument receiver calls | [Call zero-argument receivers](04-b-io.md#call-zero-argument-receivers) |
| Math | [Packing and schedules](06-math-and-algorithms.md#pack-a-shipment-and-schedule-deliveries), [materials](06-math-and-algorithms.md#estimate-materials-for-a-floor), [coordinates](06-math-and-algorithms.md#locate-a-point-on-a-circle) |
| Deterministic key hashing | [Hash supported keys consistently](03-functions-and-data.md#hash-supported-keys-consistently) |
| Typed maps (`map.new`, `map.set`, `map.get`, `map.remove`, `map.contains`, `map.clear`, `map.len`, `map.keys`, `map.values`) | [Store keyed values in a typed map](03-functions-and-data.md#store-keyed-values-in-a-typed-map) |
| Typed sets (`set.new`, `set.add`, `set.insert`, `set.remove`, `set.contains`, `set.clear`, `set.len`, `set.items`, `set.values`, `set.to_array`) | [Store unique values in a typed set](03-functions-and-data.md#store-unique-values-in-a-typed-set) |
| Compile-time function effect contracts | [Declare an effect with `@uses`](04-c-effect-contracts.md#declare-an-effect-with-uses), [propagate effects through wrappers](04-c-effect-contracts.md#propagate-effects-through-wrappers-recursion-and-generics), [implicit stream cleanup](04-c-effect-contracts.md#combine-effects-and-respect-implicit-cleanup) |
| Standard streams and file I/O | [I/O and recoverable errors](04-b-io.md) |
| Environment variable lookup | [Read environment variables](04-b-io.md#read-environment-variables) |
| Child process execution and recoverable launch errors | [Run a child process](04-b-io.md#run-a-child-process) |
| Recoverable whole-file I/O and `io.IoError` | [Handle file errors without trapping](04-b-io.md#handle-file-errors-without-trapping) |
| Filesystem queries and directory operations | [Inspect paths and manage directories](04-b-io.md#inspect-paths-and-manage-directories) |
| File metadata and richer file errors | [Inspect file metadata and richer errors](04-b-io.md#inspect-file-metadata-and-richer-errors) |
| Recoverable scoped streams and typed handles | [Use scoped streams with guaranteed cleanup](04-b-io.md#use-scoped-streams-with-guaranteed-cleanup) |
| Lexical path manipulation | [Assemble a path](04-b-io.md#assemble-a-path-before-opening-a-file) |
| Growable typed arrays (`array.push`, `array.pop`, `array.capacity`) | [Grow a typed array](05-arenas-and-ownership.md#grow-a-typed-array) |
| Growable byte buffers | [Reuse a growable buffer](05-c-buffers.md#reuse-a-growable-buffer) |
| Check-only validation and VS Code diagnostics | [Check a program without building](07-c99-and-debugging.md#check-a-program-without-building), [See diagnostics in VS Code](07-c99-and-debugging.md#see-diagnostics-in-vs-code) |
| Reproducible generated C and logical diagnostic paths | [Look behind a native executable](07-c99-and-debugging.md#look-behind-a-native-executable) |

The checklist also covers capabilities beyond the comparison matrix:
ordinary and recursive calls, comments, scoping, short-circuit logic, byte
inspection, integer and float text parsing, arena-associated function returns,
math, and compiler diagnostics. Those are taught in the chapter sequence above.

### What is not available yet?

Do not look for syntax for the following pending or unsupported capabilities.
The [feature checklist](../features.md#remaining-work-in-priority-order) records
their priorities; this book will teach them when implemented.

| Missing capability | What you can use today |
| --- | --- |
| Generic scoped returns and environment map snapshots | [Store keyed values in a typed map](03-functions-and-data.md#store-keyed-values-in-a-typed-map) for maps, [store unique values in a typed set](03-functions-and-data.md#store-unique-values-in-a-typed-set) for sets, and [owner transfer](05-d-advanced-arenas.md#move-an-arena-with-its-data) for scoped data; environment map snapshots remain pending |
| Time, networking and serialization APIs | [File metadata and richer errors](04-b-io.md#inspect-file-metadata-and-richer-errors), [filesystem queries and directory operations](04-b-io.md#inspect-paths-and-manage-directories), [recoverable whole-file results](04-b-io.md#handle-file-errors-without-trapping), and [scoped streams](04-b-io.md#use-scoped-streams-with-guaranteed-cleanup) |
| Owned-resource and scoped-view tuple leaves | [Multiple returns with string leaves](03-functions-and-data.md#return-several-values) and [structs](03-functions-and-data.md#model-a-value-with-a-struct) for named structured data |
| Payload-bearing enum variants | [Fieldless enums](03-functions-and-data.md#name-fixed-choices-with-an-enum) and [tagged `option`/`result` values](04-a-recoverable-errors.md#choose-option-or-result) |
| User-defined extension declarations, explicit-argument collection receivers, chaining, and consuming receivers | Qualified library functions and the built-in receiver forms |
| Generic scoped returns and scoped generic defaults | Generic scoped parameters and explicit `in` return contracts for concrete scoped results |
| User-defined effect providers and handlers | [Pure helpers and `@uses`](04-c-effect-contracts.md#declare-an-effect-with-uses); user `@provides` is rejected and handlers are unsupported |
| Public foreign C calls | [Generated C99](07-c99-and-debugging.md#look-behind-a-native-executable) for inspection only |
| Built-in concurrency or thread APIs | Sequential code and loops |
| Official package manager | [Relative source imports](08-local-modules.md) |

## Where to learn concepts and commands

| Reference | Lesson |
| --- | --- |
| [Programs and main](../reference/concepts/programs-and-main.md) | [Program entry point](00-getting-started.md#program-entry-point) |
| [Bindings and mutability](../reference/concepts/bindings-and-mutability.md) | [Declare variables](01-basics-and-ergonomics.md#declare-variables-using-val-and-var) |
| [Scope](../reference/concepts/scope.md) | [Understand scopes](01-basics-and-ergonomics.md#understand-scopes) |
| [Expressions and operators](../reference/concepts/expressions-and-operators.md) | [Work with numbers and booleans](01-basics-and-ergonomics.md#work-with-numbers-and-booleans) |
| [Conditionals](../reference/concepts/conditionals.md) | [Conditionals as expressions](02-control-flow.md#conditionals-as-expressions) |
| [Functions and calls](../reference/concepts/functions-and-calls.md) | [Define functions](03-functions-and-data.md#define-and-return-from-functions) |
| [Function effect contracts](../reference/concepts/effect-contracts.md) | [Make external effects visible](04-c-effect-contracts.md#declare-an-effect-with-uses) |
| [String interpolation](../reference/concepts/string-interpolation.md) | [Format values](01-basics-and-ergonomics.md#format-different-kinds-of-values) |
| [Tuple assignment](../reference/concepts/tuple-assignment.md) | [Update several variables](01-basics-and-ergonomics.md#update-several-variables-at-once) |
| [Recoverable errors](../reference/concepts/recoverable-errors.md) | [Choose option or result](04-a-recoverable-errors.md#choose-option-or-result) |
| [Contextual constructors](../reference/concepts/contextual-constructors.md) | [Use context-typed constructors](04-a-recoverable-errors.md#use-context-typed-constructors) |
| [Fallible propagation](../reference/concepts/fallible-propagation.md) | [Return failures early](04-a-recoverable-errors.md#return-failures-early-with-) |
| [Arenas and lifetimes](../reference/concepts/arenas-and-lifetimes.md) | [Choose storage](05-arenas-and-ownership.md#choose-where-storage-lives) |
| [Ownership and moves](../reference/concepts/ownership-and-moves.md) | [Moving a handle](05-b-ownership.md#moving-a-handle-does-not-move-the-storage) |
| [Views](../reference/concepts/views.md) | [Observe a view after growth](05-arenas-and-ownership.md#observe-a-view-after-growth) |
| [Modules](../reference/concepts/modules.md) | [Explore a multi-file application](08-local-modules.md#explore-a-multi-file-application) |
| [Math library](../reference/concepts/math-library.md) | [Choose integer helpers](06-math-and-algorithms.md#choose-integer-helpers-for-exact-whole-numbers) |
| [Hash library](../reference/concepts/hash-library.md) | [Hash supported keys consistently](03-functions-and-data.md#hash-supported-keys-consistently) |
| [Map library](../reference/concepts/map-library.md) | [Store keyed values in a typed map](03-functions-and-data.md#store-keyed-values-in-a-typed-map) |
| [Set library](../reference/concepts/set-library.md) | [Store unique values in a typed set](03-functions-and-data.md#store-unique-values-in-a-typed-set) |
| [Path library](../reference/concepts/path-library.md) | [Assemble a path](04-b-io.md#assemble-a-path-before-opening-a-file) |
| [I/O library](../reference/concepts/io-library.md) | [Import the I/O library](04-b-io.md#import-the-io-library) |
| [Process library](../reference/concepts/process-library.md) | [Use arguments and status](04-b-io.md#pass-arguments-and-return-process-status), [read environment variables](04-b-io.md#read-environment-variables), [run a child process](04-b-io.md#run-a-child-process) |
| [Version](../reference/cli/version.md), [build](../reference/cli/build.md), [run](../reference/cli/run.md) | [Build and run](00-getting-started.md#build-and-run) |
| [Emit C](../reference/cli/emit-c.md) | [Look behind a native executable](07-c99-and-debugging.md#look-behind-a-native-executable) |
| [Check](../reference/cli/check.md) | [Check a program without building](07-c99-and-debugging.md#check-a-program-without-building) |
| [Language server](../reference/cli/lsp.md) | [See diagnostics in VS Code](07-c99-and-debugging.md#see-diagnostics-in-vs-code) |
| [Bootstrap check](../reference/cli/bootstrap-check.md) | [Understand bootstrap stages](07-c99-and-debugging.md#understand-bootstrap-stages) |

## Keyword index

Use Find in your browser or editor to look up a name. Each row links to the lesson and the exact language rules.

| Name | Cookbook lesson | Reference |
| --- | --- | --- |
| `arena` | [Scope allocations](05-arenas-and-ownership.md#understand-an-arena-before-using-it) | [`arena`](../reference/keywords/arena.md) |
| `break` | [Control a loop](02-control-flow.md#skip-or-stop-an-iteration) | [`break`](../reference/keywords/break.md) |
| `continue` | [Control a loop](02-control-flow.md#skip-or-stop-an-iteration) | [`continue`](../reference/keywords/continue.md) |
| `else` | [Choose a branch](02-control-flow.md#choose-with-if) | [`else`](../reference/keywords/else.md) |
| `enum` | [Name fixed choices](03-functions-and-data.md#name-fixed-choices-with-an-enum) | [`enum`](../reference/keywords/enum.md) |
| `false` | [Use boolean values](01-basics-and-ergonomics.md#meet-the-primitive-types) | [`false`](../reference/keywords/false.md) |
| `for` | [Repeat a block](02-control-flow.md#repeat-while-a-condition-holds), [visit each element directly](03-functions-and-data.md#visit-each-element-directly) | [`for`](../reference/keywords/for.md) |
| `func` | [Define functions](03-functions-and-data.md#define-and-return-from-functions) | [`func`](../reference/keywords/func.md) |
| `if` | [Choose a branch](02-control-flow.md#choose-with-if) | [`if`](../reference/keywords/if.md) |
| `import` | [Share functions between files](08-local-modules.md#a-small-module) | [`import`](../reference/keywords/import.md) |
| `in` | [Count through a range](02-control-flow.md#count-through-a-range) | [`in`](../reference/keywords/in.md) |
| `native` | [Bundled native declarations](08-local-modules.md#bundled-native-declarations) | [`native`](../reference/keywords/native.md) |
| `match` | [Handle missing values](04-a-recoverable-errors.md#represent-an-expected-absence-or-failure) | [`match`](../reference/keywords/match.md) |
| `option` | [Handle missing values](04-a-recoverable-errors.md#represent-an-expected-absence-or-failure) | [`option`](../reference/keywords/option.md) |
| `owned` | [Move a handle](05-b-ownership.md#moving-a-handle-does-not-move-the-storage) | [`owned`](../reference/keywords/owned.md) |
| `?` | [Return failures early](04-a-recoverable-errors.md#return-failures-early-with-) | [`?`](../reference/keywords/propagation.md) |
| `pub` | [Share functions between files](08-local-modules.md#a-small-module) | [`pub`](../reference/keywords/pub.md) |
| `result` | [Explain failures](04-a-recoverable-errors.md#choose-option-or-result) | [`result`](../reference/keywords/result.md) |
| `return` | [Define functions](03-functions-and-data.md#define-and-return-from-functions) | [`return`](../reference/keywords/return.md) |
| `stream` | [Use scoped streams with guaranteed cleanup](04-b-io.md#use-scoped-streams-with-guaranteed-cleanup) | [`stream`](../reference/keywords/stream.md) |
| `struct` | [Group fields](03-functions-and-data.md#model-a-value-with-a-struct) | [`struct`](../reference/keywords/struct.md) |
| `tag` | [Handle missing values](04-a-recoverable-errors.md#represent-an-expected-absence-or-failure) | [`tag`](../reference/keywords/tag.md) |
| `true` | [Use boolean values](01-basics-and-ergonomics.md#meet-the-primitive-types) | [`true`](../reference/keywords/true.md) |
| `val` | [Declare bindings](01-basics-and-ergonomics.md#declare-variables-using-val-and-var) | [`val`](../reference/keywords/val.md) |
| `var` | [Declare bindings](01-basics-and-ergonomics.md#declare-variables-using-val-and-var) | [`var`](../reference/keywords/var.md) |
| `view` | [Read through a view](05-b-ownership.md#read-dynamic-storage-through-a-function) | [`view`](../reference/keywords/view.md) |
| `@uses` | [Declare effects on a function](04-c-effect-contracts.md#declare-an-effect-with-uses) | [`@uses`](../reference/keywords/uses.md) |
| `@provides` | [Understand trusted effect providers](04-c-effect-contracts.md#understand-provides-and-trusted-providers) | [`@provides`](../reference/keywords/provides.md) |

## Builtin index

| Name | Cookbook lesson | Reference |
| --- | --- | --- |
| `hash.key` | [Hash supported keys consistently](03-functions-and-data.md#hash-supported-keys-consistently) | [`hash.key`](../reference/builtins/hash-key.md) |
| `map.clear` | [Store keyed values in a typed map](03-functions-and-data.md#store-keyed-values-in-a-typed-map) | [`map.clear`](../reference/builtins/map-clear.md) |
| `map.contains` | [Store keyed values in a typed map](03-functions-and-data.md#store-keyed-values-in-a-typed-map) | [`map.contains`](../reference/builtins/map-contains.md) |
| `map.get` | [Store keyed values in a typed map](03-functions-and-data.md#store-keyed-values-in-a-typed-map) | [`map.get`](../reference/builtins/map-get.md) |
| `map.keys` | [Store keyed values in a typed map](03-functions-and-data.md#store-keyed-values-in-a-typed-map) | [`map.keys`](../reference/builtins/map-keys.md) |
| `map.len` | [Store keyed values in a typed map](03-functions-and-data.md#store-keyed-values-in-a-typed-map) | [`map.len`](../reference/builtins/map-len.md) |
| `map.new` | [Store keyed values in a typed map](03-functions-and-data.md#store-keyed-values-in-a-typed-map) | [`map.new`](../reference/builtins/map-new.md) |
| `map.remove` | [Store keyed values in a typed map](03-functions-and-data.md#store-keyed-values-in-a-typed-map) | [`map.remove`](../reference/builtins/map-remove.md) |
| `map.set` | [Store keyed values in a typed map](03-functions-and-data.md#store-keyed-values-in-a-typed-map) | [`map.set`](../reference/builtins/map-set.md) |
| `map.values` | [Store keyed values in a typed map](03-functions-and-data.md#store-keyed-values-in-a-typed-map) | [`map.values`](../reference/builtins/map-values.md) |
| `set.add` | [Store unique values in a typed set](03-functions-and-data.md#store-unique-values-in-a-typed-set) | [`set.add`](../reference/builtins/set-add.md) |
| `set.clear` | [Store unique values in a typed set](03-functions-and-data.md#store-unique-values-in-a-typed-set) | [`set.clear`](../reference/builtins/set-clear.md) |
| `set.contains` | [Store unique values in a typed set](03-functions-and-data.md#store-unique-values-in-a-typed-set) | [`set.contains`](../reference/builtins/set-contains.md) |
| `set.insert` | [Store unique values in a typed set](03-functions-and-data.md#store-unique-values-in-a-typed-set) | [`set.insert`](../reference/builtins/set-insert.md) |
| `set.items` | [Store unique values in a typed set](03-functions-and-data.md#store-unique-values-in-a-typed-set) | [`set.items`](../reference/builtins/set-items.md) |
| `set.len` | [Store unique values in a typed set](03-functions-and-data.md#store-unique-values-in-a-typed-set) | [`set.len`](../reference/builtins/set-len.md) |
| `set.new` | [Store unique values in a typed set](03-functions-and-data.md#store-unique-values-in-a-typed-set) | [`set.new`](../reference/builtins/set-new.md) |
| `set.remove` | [Store unique values in a typed set](03-functions-and-data.md#store-unique-values-in-a-typed-set) | [`set.remove`](../reference/builtins/set-remove.md) |
| `set.to_array` | [Store unique values in a typed set](03-functions-and-data.md#store-unique-values-in-a-typed-set) | [`set.to_array`](../reference/builtins/set-to-array.md) |
| `set.values` | [Store unique values in a typed set](03-functions-and-data.md#store-unique-values-in-a-typed-set) | [`set.values`](../reference/builtins/set-values.md) |
| `math.abs_int` | [Pack and schedule deliveries](06-math-and-algorithms.md#pack-a-shipment-and-schedule-deliveries) | [`math.abs_int`](../reference/builtins/abs-int.md) |
| `array.alloc` | [Allocate an array](05-arenas-and-ownership.md#allocate-using-a-size-decided-at-runtime) | [`array.alloc`](../reference/builtins/alloc.md) |
| `arena.destroy` | [Transfer and release arenas](05-d-advanced-arenas.md#transfer-an-arena-between-functions) | [`arena.destroy`](../reference/builtins/arena-destroy.md) |
| `arena.new` | [Transfer and release arenas](05-d-advanced-arenas.md#transfer-an-arena-between-functions) | [`arena.new`](../reference/builtins/arena-new.md) |
| `process.arg_at` | [Use arguments and status](04-b-io.md#pass-arguments-and-return-process-status) | [`process.arg_at`](../reference/builtins/arg-at.md) |
| `process.arg_count` | [Use arguments and status](04-b-io.md#pass-arguments-and-return-process-status) | [`process.arg_count`](../reference/builtins/arg-count.md) |
| `array.capacity` | [Grow a typed array](05-arenas-and-ownership.md#grow-a-typed-array) | [`array.capacity`](../reference/builtins/array-capacity.md) |
| `array.pop` | [Grow a typed array](05-arenas-and-ownership.md#grow-a-typed-array) | [`array.pop`](../reference/builtins/array-pop.md) |
| `array.push` | [Grow a typed array](05-arenas-and-ownership.md#grow-a-typed-array) | [`array.push`](../reference/builtins/array-push.md) |
| `buffer.append` | [Build and save text](05-c-buffers.md#reuse-a-growable-buffer) | [`buffer.append`](../reference/builtins/buffer-append.md) |
| `buffer.capacity` | [Build and save text](05-c-buffers.md#reuse-a-growable-buffer) | [`buffer.capacity`](../reference/builtins/buffer-capacity.md) |
| `buffer.clear` | [Build and save text](05-c-buffers.md#reuse-a-growable-buffer) | [`buffer.clear`](../reference/builtins/buffer-clear.md) |
| `buffer.len` | [Build and save text](05-c-buffers.md#reuse-a-growable-buffer) | [`buffer.len`](../reference/builtins/buffer-len.md) |
| `buffer.new` | [Create a byte buffer](05-c-buffers.md#build-text-incrementally) | [`buffer.new`](../reference/builtins/buffer-new.md) |
| `buffer.pop` | [Build and save text](05-c-buffers.md#reuse-a-growable-buffer) | [`buffer.pop`](../reference/builtins/buffer-pop.md) |
| `buffer.push` | [Build and save text](05-c-buffers.md#reuse-a-growable-buffer) | [`buffer.push`](../reference/builtins/buffer-push.md) |
| `buffer.string` | [Build and save text](05-c-buffers.md#reuse-a-growable-buffer) | [`buffer.string`](../reference/builtins/buffer-string.md) |
| `buffer.with_capacity` | [Create a byte buffer](05-c-buffers.md#build-text-incrementally) | [`buffer.with_capacity`](../reference/builtins/buffer-with-capacity.md) |
| `math.ceil` | [Estimate materials](06-math-and-algorithms.md#estimate-materials-for-a-floor) | [`math.ceil`](../reference/builtins/ceil.md) |
| `math.clamp_float` | [Estimate materials](06-math-and-algorithms.md#estimate-materials-for-a-floor) | [`math.clamp_float`](../reference/builtins/clamp-float.md) |
| `math.clamp_int` | [Pack and schedule deliveries](06-math-and-algorithms.md#pack-a-shipment-and-schedule-deliveries) | [`math.clamp_int`](../reference/builtins/clamp-int.md) |
| `math.cos` | [Calculate coordinates](06-math-and-algorithms.md#locate-a-point-on-a-circle) | [`math.cos`](../reference/builtins/cos.md) |
| `io.eprint` | [Write diagnostics](04-b-io.md#read-input-one-line-at-a-time) | [`io.eprint`](../reference/builtins/eprint.md) |
| `io.eprintln` | [Write diagnostics](04-b-io.md#read-input-one-line-at-a-time) | [`io.eprintln`](../reference/builtins/eprintln.md) |
| `process.env` | [Read environment variables](04-b-io.md#read-environment-variables) | [`process.env`](../reference/builtins/process-env.md) |
| `process.exit_code` | [Use arguments and status](04-b-io.md#pass-arguments-and-return-process-status) | [`process.exit_code`](../reference/builtins/exit-code.md) |
| `process.run` | [Run a child process](04-b-io.md#run-a-child-process) | [`process.run`](../reference/builtins/process-run.md) |
| `math.fabs` | [Estimate materials](06-math-and-algorithms.md#estimate-materials-for-a-floor) | [`math.fabs`](../reference/builtins/fabs.md) |
| `io.create_dir` | [Inspect paths and manage directories](04-b-io.md#inspect-paths-and-manage-directories) | [`io.create_dir`](../reference/builtins/create-dir.md) |
| `io.create_dir_all` | [Inspect paths and manage directories](04-b-io.md#inspect-paths-and-manage-directories) | [`io.create_dir_all`](../reference/builtins/create-dir-all.md) |
| `io.exists` | [Inspect paths and manage directories](04-b-io.md#inspect-paths-and-manage-directories) | [`io.exists`](../reference/builtins/exists.md) |
| `io.file_close` | [Stream files](04-b-io.md#process-lines-and-append-output) | [`io.file_close`](../reference/builtins/file-close.md) |
| `io.file_open_append` | [Stream files](04-b-io.md#process-lines-and-append-output) | [`io.file_open_append`](../reference/builtins/file-open-append.md) |
| `io.file_open_read` | [Stream files](04-b-io.md#process-lines-and-append-output) | [`io.file_open_read`](../reference/builtins/file-open-read.md) |
| `io.file_open_write` | [Stream files](04-b-io.md#process-lines-and-append-output) | [`io.file_open_write`](../reference/builtins/file-open-write.md) |
| `io.file_read_line` | [Stream files](04-b-io.md#process-lines-and-append-output) | [`io.file_read_line`](../reference/builtins/file-read-line.md) |
| `io.file_write` | [Stream files](04-b-io.md#process-lines-and-append-output) | [`io.file_write`](../reference/builtins/file-write.md) |
| `io.is_directory` | [Inspect paths and manage directories](04-b-io.md#inspect-paths-and-manage-directories) | [`io.is_directory`](../reference/builtins/is-directory.md) |
| `io.is_file` | [Inspect paths and manage directories](04-b-io.md#inspect-paths-and-manage-directories) | [`io.is_file`](../reference/builtins/is-file.md) |
| `io.metadata` | [Inspect file metadata and richer errors](04-b-io.md#inspect-file-metadata-and-richer-errors) | [`io.metadata`](../reference/builtins/metadata.md) |
| `math.to_float` | [Convert numbers](01-basics-and-ergonomics.md#convert-between-integers-and-floats) | [`math.to_float`](../reference/builtins/float.md) |
| `math.floor` | [Estimate materials](06-math-and-algorithms.md#estimate-materials-for-a-floor) | [`math.floor`](../reference/builtins/floor.md) |
| `math.gcd` | [Pack and schedule deliveries](06-math-and-algorithms.md#pack-a-shipment-and-schedule-deliveries) | [`math.gcd`](../reference/builtins/gcd.md) |
| `math.to_int` | [Convert numbers](01-basics-and-ergonomics.md#convert-between-integers-and-floats) | [`math.to_int`](../reference/builtins/int.md) |
| `math.isqrt` | [Pack and schedule deliveries](06-math-and-algorithms.md#pack-a-shipment-and-schedule-deliveries) | [`math.isqrt`](../reference/builtins/isqrt.md) |
| `math.lcm` | [Pack and schedule deliveries](06-math-and-algorithms.md#pack-a-shipment-and-schedule-deliveries) | [`math.lcm`](../reference/builtins/lcm.md) |
| `math.max_int` | [Pack and schedule deliveries](06-math-and-algorithms.md#pack-a-shipment-and-schedule-deliveries) | [`math.max_int`](../reference/builtins/max-int.md) |
| `math.min_int` | [Pack and schedule deliveries](06-math-and-algorithms.md#pack-a-shipment-and-schedule-deliveries) | [`math.min_int`](../reference/builtins/min-int.md) |
| `text.parse_float` | [Parse measurements](04-b-io.md#parse-measurements) | [`text.parse_float`](../reference/builtins/parse-float.md) |
| `text.parse_int` | [Parse whole numbers](04-b-io.md#parse-whole-numbers) | [`text.parse_int`](../reference/builtins/parse-int.md) |
| `math.pow` | [Estimate materials](06-math-and-algorithms.md#estimate-materials-for-a-floor) | [`math.pow`](../reference/builtins/pow.md) |
| `io.open_append` | [Use scoped streams with guaranteed cleanup](04-b-io.md#use-scoped-streams-with-guaranteed-cleanup) | [`io.open_append`](../reference/builtins/open-append.md) |
| `io.open_read` | [Use scoped streams with guaranteed cleanup](04-b-io.md#use-scoped-streams-with-guaranteed-cleanup) | [`io.open_read`](../reference/builtins/open-read.md) |
| `io.open_write` | [Use scoped streams with guaranteed cleanup](04-b-io.md#use-scoped-streams-with-guaranteed-cleanup) | [`io.open_write`](../reference/builtins/open-write.md) |
| `io.print` | [Choose an output stream](04-b-io.md#standard-output-and-standard-error) | [`io.print`](../reference/builtins/print.md) |
| `io.println` | [Choose an output stream](04-b-io.md#standard-output-and-standard-error) | [`io.println`](../reference/builtins/println.md) |
| `io.read_dir` | [Inspect paths and manage directories](04-b-io.md#inspect-paths-and-manage-directories) | [`io.read_dir`](../reference/builtins/read-dir.md) |
| `io.read_file` | [Work with whole files](04-b-io.md#read-and-write-an-entire-file) | [`io.read_file`](../reference/builtins/read-file.md) |
| `io.read_file_result` | [Handle file errors without trapping](04-b-io.md#handle-file-errors-without-trapping) | [`io.read_file_result`](../reference/builtins/read-file-result.md) |
| `io.read_line` | [Read standard input](04-b-io.md#read-input-one-line-at-a-time) | [`io.read_line`](../reference/builtins/read-line.md) |
| `io.remove_dir` | [Inspect paths and manage directories](04-b-io.md#inspect-paths-and-manage-directories) | [`io.remove_dir`](../reference/builtins/remove-dir.md) |
| `io.remove_file` | [Inspect paths and manage directories](04-b-io.md#inspect-paths-and-manage-directories) | [`io.remove_file`](../reference/builtins/remove-file.md) |
| `io.rename` | [Inspect paths and manage directories](04-b-io.md#inspect-paths-and-manage-directories) | [`io.rename`](../reference/builtins/rename.md) |
| `io.stream_close` | [Use scoped streams with guaranteed cleanup](04-b-io.md#use-scoped-streams-with-guaranteed-cleanup) | [`io.stream_close`](../reference/builtins/stream-close.md) |
| `io.stream_read_line` | [Use scoped streams with guaranteed cleanup](04-b-io.md#use-scoped-streams-with-guaranteed-cleanup) | [`io.stream_read_line`](../reference/builtins/stream-read-line.md) |
| `io.stream_write` | [Use scoped streams with guaranteed cleanup](04-b-io.md#use-scoped-streams-with-guaranteed-cleanup) | [`io.stream_write`](../reference/builtins/stream-write.md) |
| `arena.relocate` | [Promote allocations](05-d-advanced-arenas.md#promote-a-nested-arena-without-copying) | [`arena.relocate`](../reference/builtins/relocate.md) |
| `math.round` | [Estimate materials](06-math-and-algorithms.md#estimate-materials-for-a-floor) | [`math.round`](../reference/builtins/round.md) |
| `math.sin` | [Calculate coordinates](06-math-and-algorithms.md#locate-a-point-on-a-circle) | [`math.sin`](../reference/builtins/sin.md) |
| `array.slice` | [Take a full view without moving the owner](05-b-ownership.md#take-a-full-view-without-moving-the-owner) | [`array.slice`](../reference/builtins/slice.md) |
| `math.sqrt` | [Estimate materials](06-math-and-algorithms.md#estimate-materials-for-a-floor) | [`math.sqrt`](../reference/builtins/sqrt.md) |
| `text.byte` | [Read and slice bytes](04-b-io.md#inspect-bytes-and-slice-text) | [`text.byte`](../reference/builtins/text-byte.md) |
| `text.slice` | [Read and slice bytes](04-b-io.md#inspect-bytes-and-slice-text) | [`text.slice`](../reference/builtins/text-slice.md) |
| `io.write_file` | [Work with whole files](04-b-io.md#read-and-write-an-entire-file) | [`io.write_file`](../reference/builtins/write-file.md) |
| `io.write_file_result` | [Handle file errors without trapping](04-b-io.md#handle-file-errors-without-trapping) | [`io.write_file_result`](../reference/builtins/write-file-result.md) |

## Find an answer quickly

- **What syntax is accepted?** Read the [language reference](../reference/README.md),
  then the relevant keyword or concept page.
- **What does a builtin do?** Read the [builtin reference](../reference/builtins/README.md).
- **Want a complete program to run?** Browse the [example index](../examples/README.md).
- **Want to know what is implemented?** Check the [feature checklist](../features.md).

## How recipes are verified

Save any `helio` block as a standalone `.hlo` file and run it with
`./helio run`. When adding a recipe, follow its `helio` fence with a `text`
fence containing the exact stdout, preserving spaces and line breaks. Use
unindented triple-backtick fences. The runner labels recipes by chapter and
their order in that chapter.

`make test` extracts these pairs and uses the same checks as the runnable
examples. It verifies `build`, `run`, and standalone compilation of `emit-c`
output with strict C99 flags. Each path must exit successfully, match stdout,
and leave stderr empty. `sh tests/bootstrap.sh` enforces the bootstrap-only
Stage 0 seed subset and runs the complete hosted suite on Stages 1 and 2,
including local modules, check, and LSP, while comparing generated compiler C
byte for byte and machine-checking the retained C header/include surface. The
[standalone examples](../examples/README.md) have their own
assertions in [tests/suite.sh](../../tests/suite.sh).

| Library | Lesson |
| --- | --- |
| [Arena library](../reference/concepts/arena-library.md) | [Import storage libraries](05-arenas-and-ownership.md#import-storage-libraries) |
| [Array library](../reference/concepts/array-library.md) | [Import storage libraries](05-arenas-and-ownership.md#import-storage-libraries) |
| [Buffer library](../reference/concepts/buffer-library.md) | [Import storage libraries](05-arenas-and-ownership.md#import-storage-libraries) |
| [Text library](../reference/concepts/text-library.md) | [Parse text through its library](04-a-recoverable-errors.md#parse-text-through-its-library) |

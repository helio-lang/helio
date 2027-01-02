<div align="center">
    <img src="assets/helio-icon.svg" width="64" align="absmiddle" alt="" />
    <h1>The Helio Programming Language</h1>
</div>

[![CI](https://github.com/suvankar-mitra/helio/actions/workflows/ci.yml/badge.svg)](https://github.com/suvankar-mitra/helio/actions/workflows/ci.yml)
[![License: Apache 2.0](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](LICENSE)

Helio is a small, experimental, statically typed language aiming at
general-purpose programming. It compiles to C99 and then to native executables.
Its goal is to be safe, readable, and enjoyable for people writing real
programs. Common tasks should need little ceremony;
explicit control should remain available when a program needs it. Helio combines
Kotlin-style bindings, explicit value semantics, structured control flow, and
lexical arenas instead of a garbage collector.

**Helio's compiler is self-hosted.** Its lexer, parser, checker, C99 emitter,
CLI, and language server are written in Helio. A small C seed builds the first
hosted stage; hosted stages use a C99 runtime and narrow host shim without
linking seed compiler code. Stage 1 builds Stage 2 with byte-identical compiler
C and matching hosted behavior. See the [self-hosting milestone](ROADMAP.md).

Helio is a hobby project exploring language design and memory management. It
was built primarily with AI coding agents under human direction.

```helio
import io;

func greet(name: string = "world") -> string {
    "Hello, $name!";
}

@uses console
func main() {
    io.println(greet(name: "Helio"));
}
```

```text
Hello, Helio!
```

Console and file I/O use the bundled `io` library, including `io.println` and
`io.read_file`. Global I/O aliases have been removed; import the library and qualify each call.  See the [I/O reference](doc/reference/concepts/io-library.md).
Use `import process;` for `process.arg_count`, `process.arg_at`,
`process.exit_code`, `process.env`, and checked synchronous `process.run`;
their global spellings have been removed. See the
[process reference](doc/reference/concepts/process-library.md).

## Website

[https://heliolang.suvankar.cc](https://heliolang.suvankar.cc)

## Quick start

You need macOS or Linux, a POSIX shell, Git, Make, and a C compiler (Clang or
GCC). No language-specific package manager or external library installation
is required.

```sh
git clone https://github.com/suvankar-mitra/helio.git
cd helio
make
./helio --version
./helio run doc/examples/basics/hello_world.hlo
```

Save the program above as `hello.hlo` and run it with
`./helio run hello.hlo`, or build an executable:

```sh
./helio build hello.hlo -o /tmp/helio-hello
/tmp/helio-hello
./helio emit-c hello.hlo
./helio check hello.hlo
```

`make` builds the C seed (`helio_stage0`) and then the hosted compiler
(`helio`). Set `CC=clang` or `CC=gcc` to choose a C compiler. The Helio
compiler uses the checkout's runtime and standard library, whose location
is captured at build time; rebuild if you move the checkout.

## What Helio supports

- Immutable `val`, mutable `var`, local type inference and statically typed
  functions, with named arguments and defaults.
- Value structs, fieldless enums with exhaustive matching, fixed-size arrays,
  checked indexing, integer arithmetic, and compile-time specialization of
  length-independent array parameters.
- Expression-oriented conditionals, condition, range, and direct array
  iteration loops, and recursion.
- Nested tuple assignment and multiple returns for `int`, `float`, `bool`, and `string`, including text forwarding and caller-supplied result storage.
- Strings, interpolation, recoverable errors using `option`, `result`,
  context-typed `some`/`none`/`ok`/`err`, `match`, and postfix `?`, and
  built-in receiver calls such as `value.byte(i)`, `value.slice(a, b)`,
  `values.capacity`, and `value.parse_int` (zero-argument receivers may omit
  parentheses).
- Automatic storage for local, per-iteration and returned text.
- Lexical arenas, move-only `owned[T]` handles, read-only `view[T]` aliases,
  explicit full-view slices with `array.slice(source)`, caller-provided arena
  capabilities, and zero-copy nested arena relocation. Direct `for value in
  collection` iteration reads fixed arrays, owned arrays, and views without
  moving the collection or allowing conflicting mutation during the loop.
- Mutable byte/text buffers, standard streams, file I/O, recoverable
  file metadata, filesystem queries and directory operations, detailed
  `io.IoError` failures, local source modules, managed environment lookup,
  checked synchronous child process execution with recoverable launch errors,
  and a small math library.
- Typed maps through `import map;` and `map[K, V]` handles with
  `map.new`, `map.len`, `map.get`, `map.set`, `map.remove`, `map.contains`,
  `map.clear`, `map.keys`, and `map.values`, plus typed sets through
  `import set;` and `set[K]` handles with `set.new`, `set.len`, `set.add`
  (`set.insert`), `set.remove`, `set.contains`, `set.clear`, and insertion-order
  snapshots `set.items` (`set.values`, `set.to_array`). Keys are `int`, `bool`,
  `string`, or fieldless enums; key equality and deterministic `hash.key`
  hashing follow ADR 0063. Maps and sets copy string keys (and map values) into
  their arena, preserve insertion order, and expose independent snapshots.
  Environment map snapshots remain planned (PC3).
- Compile-time function effect contracts: `@uses` declares the effects a
  function may exercise (`console`, `filesystem`, `process`, `clock`), callers
  cover their callees transitively, and `@provides` is restricted to trusted
  bundled libraries and runtime bindings. Stream scopes account for implicit
  filesystem cleanup.

### A closer look at memory

Helio can reclaim a temporary message after each loop iteration. A function
returning a string can build it directly in storage supplied by the caller.
See [a greeting that survives an explicit block](doc/examples/memory/caller-text.hlo).

[Local arrays and byte buffers](doc/examples/memory/local-collections.hlo) can use
[iteration storage](doc/examples/memory/iteration-collections.hlo) or function
storage. Callers also provide storage for [fresh owned results](doc/examples/memory/fresh-collections.hlo).
[Arrays of strings](doc/examples/memory/collection-text.hlo) work too. Pass an arena explicitly to specify the
exact destination, as in this example.

```helio
import array;
import io;

func fill(memory: arena) -> owned[int] in memory {
    array.alloc(memory, 3, 14);
}

@uses console
func main() {
    arena scratch {
        val values = fill(scratch);
        val window = array.slice(values, 0, 2);
        io.println(window[0]);
    }
}
```

This prints `14`. The `in memory` return contract ties the returned handle
to the caller's arena. The compiler rejects escaping arena-backed storage and
reads of moved handles. Views share the backing allocation without owning it.
See [arenas and lifetimes](doc/reference/concepts/arenas-and-lifetimes.md)
for the rules and limitations.

## Documentation

| I want to… | Start here |
| --- | --- |
| Learn the language from scratch | [The Helio Book](doc/cookbook/README.md) |
| Look up syntax or a builtin | [Language reference](doc/reference/README.md) |
| Run complete programs | [Examples](doc/examples/README.md) |
| Compare Helio with other languages | [Capability matrix](doc/language-capability-comparison.md) · [Syntax comparison](doc/syntax-comparison.md) |
| Understand the compiler | [Compiler architecture](doc/compiler.md) |
| Work on compiler internals | [Internals guide](doc/internals/README.md) · [Architecture decisions](doc/internals/decisions/README.md) |
| Set up syntax highlighting and diagnostics | [VS Code extension](editors/vscode-helio/README.md) |
| See what is supported or planned | [Feature checklist](doc/features.md) · [Roadmap](ROADMAP.md) |

The [human ergonomics plan](doc/internals/human-ergonomics-plan.md) records
the implemented H1 recoverable-error simplification, revised H2 explicit
full-view slices, H3a recoverable whole-file I/O, H3b scoped streams, and P1
nested tagged match patterns.

## Bootstrap

Helio is self-hosted. The hosted compiler implements the lexer, parser,
checker, semantic/layout and context helpers, builtin catalog, ordered C99
emission, source/module loading, request-local checking with overlays, CLI
dispatch, and stdio LSP transport in Helio. Hosted Stage 1 and Stage 2 build as
one generated C translation unit and link only the narrow internal runtime host
header for borrowed model storage, OS/process services, stdio transport, and
request-local error recovery; they link no `stage0/` compiler support files.
Stage 0 is a bootstrap-only C seed: it compiles one root unit plus the bundled
standard-library imports needed by `compiler/*.hlo` in internal mode, and
rejects local modules, public CLI commands, check, and LSP.

```text
Stage 0 (bootstrap-only C seed)
    └── compiles compiler/*.hlo into Stage 1
          └── recompiles compiler/*.hlo into Stage 2 (byte-identical fixpoint)
```

To verify the compiler locally:

```sh
make test
make bootstrap-check
sh benchmarks/run.sh
sh benchmarks/clbg.sh --verify-only
sh benchmarks/self-compile.sh --candidate ./helio
```

The bootstrap check enforces the Stage 0 seed subset, compares compiler C byte
for byte (including Stage 0–2), machine-verifies the retained C host-header
allowlists and hosted compiler include/dependency surface, and runs the complete
hosted regression suite on Stages 1 and 2, including local source modules,
`helio check`, and LSP, with matching fixture C, diagnostics, and native
behavior. See the
[pass-by-pass breakdown](doc/compiler.md),
[benchmark methodology](benchmarks/README.md), and the
[CLBG kernel scoreboard](benchmarks/SCOREBOARD.md).

## Status and limitations

Helio is experimental, pre-1.0 software. **Do not use it in production.**
Breaking changes and compiler bugs are expected; the project has not been
security audited. The `v1.0.0` target is a self-hosted, stable language with
core collections, file and process operations, TCP networking, and safe
threads. See the [roadmap target](ROADMAP.md#v100-target) and
[feature checklist](doc/features.md#v100-capability-workstream).

The current compiler reports `Helio 0.3.21-dev (Luna)`; the latest release is `v0.2.0`.
See the [release notes](CHANGELOG.md) for changes since that tag. CI targets
Ubuntu with GCC. macOS with Clang is tested locally.
Other POSIX systems are unverified, and native Windows is unsupported.

Helio has no package manager, garbage collector, or stack-unwinding
exceptions. Lexical arenas support nested relocation. Transferable arena
owners can travel with their data in move-only structs. Concatenated and interpolated
text built inside a lexical arena is reclaimed with that arena; outside one,
local text can be reclaimed on iteration or function exit. Callers supply
storage for ordinary returned text, including strings in copyable aggregates and text leaves in multiple-return shapes.
Repeated assignments to outer bindings can accumulate bytes until their
arena ends. Retained values and uncertain lifetimes can use process storage.
See the [memory roadmap](ROADMAP.md#memory-management) and
[feature checklist](doc/features.md) for future work. `./helio check` performs
disk-backed checking and `./helio lsp` provides diagnostics-only editor support
over stdio for the local VS Code extension; completion, hover, navigation,
formatting, and code actions are not implemented yet.

## Contributing and authorship

Helio began through discussions with Gemini. The human maintainer reviews the
work and has final say on design and release decisions. Codex has served as
lead architect and developer, with Gemini as an occasional brainstorming
helper. DeepSeek also contributes as a developer, with Codex reviewing its work.

Feedback on the language design, compiler architecture, memory model, and
diagnostics is welcome. See the [contribution guide](CONTRIBUTING.md).

Licensed under the [Apache License 2.0](LICENSE).

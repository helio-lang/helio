# 0028 — Declare bundled native bindings in Helio source

Accepted. Supersedes the export-list mechanism in [0026](0026-qualified-io.md)
and [0027](0027-qualified-process.md). The bundled `io.hlo` and `process.hlo`
files now declare every public native function and its signature:

```helio
pub native func arg_count() -> int;
```

`native` is contextual syntax accepted only for public function declarations in
the bundled I/O and process modules. Native declarations end in `;` and have no
Helio body. The parser checks each declaration against a preinstalled intrinsic:
name, parameter types, arity, and result must agree. Duplicate or unknown
bindings, mismatched signatures, and native declarations in ordinary source
files fail before C compilation. The files determine which intrinsics their
modules export; the loader no longer lists exports.

`any` is available only as a native parameter type. It represents the existing
printing intrinsic's primitive argument check and cannot appear in ordinary
Helio declarations. It is not a general dynamic type.

The C runtime and builtin registry still own native implementations and their
compatibility globals. The hosted parser uses a small C bridge for declaration
validation and symbol attachment; the Stage 0 seed parses the same declarations.
Both qualified and unqualified calls reach the same intrinsic. Changing a
binding's runtime behavior or removing globals requires a separate decision.

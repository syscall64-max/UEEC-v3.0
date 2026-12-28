# Stage 13 — UEEC Symbol Resolver

## Status

Initial implementation and local validation completed.

Documentation date: 2026-12-28

Baseline: e0c5a75

## Objective

Implement an independent symbol resolver for UEEC v3.0
using the validated Stage 10 container reader and
Stage 12 metadata modules.

Preserve the historical UEEC v2.0 explicit library
registration and dependency resolution principles.

Symbol resolution is independent of runtime memory
allocation, address calculation and relocation application.

## Implementation

| Module | Responsibility |
|---|---|
| ueec_registry | Explicit library registration |
| ueec_export_lookup | Named export lookup |
| ueec_import_resolve | Individual import resolution |
| ueec_dependency_graph | Dependency graph and ordering |
| ueec_dependency_build | Automatic dependency discovery |
| ueec_binding_plan | Integrated symbol binding plan |

Implementation language: C17.

## Library Registry

Libraries receive stable registry identifiers from 1 to 128.

Registry identifier zero is reserved for the root
consumer in the dependency graph and binding plan.

Library registration names are explicit aliases.
They need not match serialized package names.

Names are compared exactly and case-sensitively.
Duplicate registration names are rejected.

Multiple aliases may reference the same package view.
They remain distinct registry identities.

Registered package views, names and underlying
container buffers are borrowed, not owned.

Their lifetimes must cover all resolver operations.

## Export Lookup

The initial profile supports historical SIMPLE_FLAT16
named export tables.

Export records are decoded using Stage 12 modules.

Binary search is used within each sorted export table.

The result contains:

- Package-local section index.
- Container-global section index.
- Section-relative symbol offset.
- Section type.

No runtime address is returned.

A persistent export index is deferred.

## Import Resolution

Named imports are resolved against explicitly
registered libraries.

Missing libraries and missing symbols are rejected.

Ordinal import metadata can be decoded by Stage 12,
but ordinal resolution remains unsupported.

## Dependency Graph

Dependencies are discovered from IMPORT sections.

Breadth-first traversal discovers reachable packages.

Depth-first traversal detects cycles and produces
dependency-first ordering.

The initial implementation uses a fixed adjacency
matrix with 129 nodes, including the root.

Unreachable dependencies do not enter the binding plan.

Independent traversal choices are deterministic
according to registry identifiers.

## Symbol Binding Plan

Each binding describes:

- Consumer identifier.
- Destination local section.
- Destination global section.
- Destination offset.
- Provider identifier.
- Source local section.
- Source global section.
- Source section type.
- Source symbol offset.

The binding plan owns its dynamically allocated
binding array.

The result must be zero-initialized before construction.

Use ueec_binding_plan_destroy() to release the plan.

Partially constructed plans are discarded on failure.

Global section indexes are scoped to their corresponding
containers. Equal indexes in different containers do
not imply shared runtime memory.

Runtime memory sharing and relocation application
remain loader responsibilities.

The binding plan is an internal representation,
not a new serialized UEEC structure.

## Inspection Utility

Build:

    make all

Resolve application imports:

    ./ueec_resolve_info \
        ../11_elf_to_ueec/app.ueec \
        math ../11_elf_to_ueec/libmath.ueec

Resolve mixed relocation and import metadata:

    ./ueec_resolve_info \
        ../11_elf_to_ueec/mixed.ueec \
        math ../11_elf_to_ueec/libmath.ueec

The initial CLI accepts one package per container.

The resolver API operates on selected package views.

No payload execution is performed.

## Validation

All compilation and testing were performed
on the owner's local computer.

| Test category | Passed | Failed |
|---|---:|---:|
| Library Registry | 24 | 0 |
| Export Lookup | 20 | 0 |
| Import Resolution | 24 | 0 |
| Dependency Graph | 21 | 0 |
| Automatic Dependency Graph | 18 | 0 |
| Binding Plan | 19 | 0 |
| Multi-Library Integration | 17 | 0 |
| Independent CLI Regression | 261 | 0 |
| Total | 404 | 0 |

CLI regression breakdown:

- Positive controls: 7.
- Negative controls: 20.
- Truncated prefixes: 234.

Additional validated cases:

- Twelve-library dependency chain.
- Twenty-four resolved bindings.
- Dynamic binding array growth.
- Shared dependency traversal.
- Missing direct and transitive dependencies.
- Self-dependency and dependency cycles.
- Rollback after partial symbol resolution.
- Unreachable dependency handling.

## Artifact Preservation

Previous-stage reference artifacts: 177.

Pre-regression and post-regression SHA-256
comparisons: PASS (354/354).

No new permanent binary reference artifacts.

Generated test containers are temporary and are
validated using the existing container reader.

## Sanitizer Results

- AddressSanitizer: PASS.
- UndefinedBehaviorSanitizer: PASS.
- Leak detection: enabled.
- Sanitizer diagnostic files: 0.
- Standard build restoration: PASS.

Standard regression:

    make -B check

Sanitizer regression:

    ./check_sanitizers.sh

## Limitations

The initial resolver targets the existing Linux x86-64
metadata validation profile.

The Stage 13 functional fixtures exercise little-endian
containers. Independent big-endian resolver regression
remains future work.

Ordinal export resolution is not implemented.

The CLI currently requires single-package containers.

Resolver performance benchmarking and persistent
export indexing are deferred.

Runtime address calculation, relocation application,
memory mapping and payload execution are not implemented
in this stage.

## Next Stage

Stage 14 — Relocation Engine Integration.

Reuse validated RELOCATION metadata and the Stage 13
symbol binding plan to prepare relocation operations.

The UEEC container wire format remains unchanged.

## Development Policy

Follow the repository AGENTS.md.

All compilation and testing must take place
on the owner's local computer.

GitHub Actions must remain disabled.

# Stage 15 — UEEC Multi-module Linker

## Status

- Project: UEEC v3.0
- Validation date: 2026-12-30
- Main baseline: b5b7b19
- Branch: stage-15-multi-module-linker
- Status: Initial multi-module linker implemented and validated.
- Implementation language: C17.

## Objective

Combine independently compiled object modules into a
single UEEC container while preserving the independent
package identity of each module.

Reuse previously validated UEEC components without
changing the agreed UEEC v3.0 base container format.

## Compiler-integrated Pipeline

    C source modules
        -> GCC
        -> Independent ELF64 ET_REL objects
        -> Stage 08 ELF parser
        -> Stage 09 Intermediate Representation
        -> Stage 11 ELF-to-UEEC converter
        -> Independent UEEC packages
        -> Stage 15 Multi-module Linker
        -> Multi-package UEEC container
        -> Stage 13 Symbol Resolver
        -> Validated symbol binding plan

Each converted object module retains its own package.

Package-local section references are preserved.

Global section indexes are assigned during
multi-package container construction.

## Components

| Component | Responsibility |
|---|---|
| ueec_link_input | Input container and metadata validation |
| ueec_link_mapping | Global section mapping |
| ueec_link_names | Package name table construction |
| ueec_link_container | Multi-package container serialization |
| ueec_link_binding | Integrated symbol dependency validation |
| ueec_link | Command-line interface |

## Initial Profile

- Linux x86-64 LP64.
- Independently validated single-package input containers.
- Multiple output packages.
- Unique, nonempty package names.
- Case-sensitive name comparison.
- Package-local section order preserved.
- Sequential global section assignment.
- One common HEADER section.
- No section sharing or content deduplication.

The initial profile supports both metadata byte orders.

All inputs must use the same metadata byte order.

Mixed container formats are supported.

The output format is at least as wide as the widest
input format and is promoted when necessary.

Metadata payload encodings remain unchanged.

## Package and Section Preservation

The following properties are preserved:

- Package target and system identifiers.
- Package flags.
- Package names.
- Local section indexes and order.
- Section types.
- Logical data sizes.
- Section sizes.
- File-backed payload bytes.
- Memory-only section representation.
- RELOCATION, EXPORT and IMPORT payload bytes.

The original HEADER is replaced with a newly calculated
common container HEADER.

Original padding bytes are not treated as payload.
The existing writer generates canonical zero padding.

## Command-line Interface

Structural container construction:

    ./ueec_link -o combined.ueec app.ueec libmath.ueec

Construction with dependency validation:

    ./ueec_link --root 0 \
        -o combined.ueec app.ueec libmath.ueec

The root argument identifies an output package index.

A program package may be selected independently of its
position in the container.

Library packages are registered using their internal
package names.

The Stage 13 registry capacity of 128 libraries remains
an initial symbol resolver profile limitation.

The structural linker is not restricted to that
registry capacity.

Existing output files are not overwritten.

The output is written to a temporary file and published
using a non-overwriting hard link.

If dependency validation fails, the requested output
is not published.

Publication requires filesystem hard-link support.
Crash-durability guarantees are not established.

## Initial Multi-package Experiment

Inputs:

- app.ueec
- libmath.ueec

Output:

| Property | Value |
|---|---:|
| Packages | 2 |
| Names | 2 |
| Mappings | 5 |
| Global sections | 6 |
| HEADER size | 101 bytes |
| Payload size | 117 bytes |
| Total file size | 218 bytes |

Observed SHA-256:

    fc70d454f6f25789481f937427f5b54349df23f5ac850eab86b23b37bba9ed23

Container validation: PASS.

Metadata validation: PASS.

Symbol binding validation: PASS.

Structural and dependency-validated output containers
are byte-identical.

## Global Binding Experiment

Application and library ordering:

    consumer=0 destination=2:0 global=2 provider=1 symbol=1:0 global=4
    consumer=0 destination=2:8 global=2 provider=1 symbol=1:16 global=4

Reversed package ordering:

    consumer=1 destination=2:0 global=4 provider=0 symbol=1:0 global=1
    consumer=1 destination=2:8 global=4 provider=0 symbol=1:16 global=1

The symbol binding plan preserves local and global
section identities.

No runtime addresses are calculated or serialized.

## Format Promotion Experiment

The synthetic promotion experiment combines
256 independently validated 16-bit containers.

Each input has a distinct 255-byte package name.

The combined metadata size exceeds the 16-bit
section size limit.

Observed output:

- Input container format: 16-bit.
- Output container format: 32-bit.
- Combined HEADER size: 71700 bytes.
- Container validation: PASS.
- Package metadata validation: PASS.

This is a structural format promotion experiment,
not a 256-library execution experiment.

## Transitive Dependency Experiment

- Synthetic library chain: 12 libraries.
- Root program packages: 1.
- Total packages: 13.
- Resolved symbol bindings: 24.
- Dependency-first ordering: PASS.
- Reassigned global section validation: PASS.
- Missing transitive provider rejection: PASS.
- Dependency cycle rejection: PASS.

The generated bridge libraries reuse validated
CODE, EXPORT, INIT_DATA and IMPORT sections.

This is a symbol binding experiment. The generated
library chain is not a native execution workload.

## Compiler Pipeline Experiment

Five C modules are compiled independently by GCC
during the regression:

| Package | Role | Source |
|---|---|---|
| app | Program | Stage 11 fixture_import.c |
| math | Library | Stage 11 fixture_library.c |
| mixed | Program | Stage 11 fixture_mixed.c |
| stats_app | Program | fixture_stats_app.c |
| stats | Library | fixture_stats.c |

The five resulting ELF64 ET_REL objects are converted
into five independent UEEC packages.

The resulting packages are combined into one container.

Three independent program roots are selected:

- Root 0: app.
- Root 2: mixed.
- Root 3: stats_app.

Each root resolves two imported symbols.

The stats library exports a function and a global
variable in UNINIT_DATA.

The stats_app package imports both symbols.

Observed results:

- Generated ELF objects: 5.
- Generated UEEC packages: 5.
- Combined UEEC file size: 612 bytes.
- All package metadata validation: PASS.
- External function references: PASS.
- External data references: PASS.
- Mixed relocation and import preservation: PASS.
- Root-independent serialized output: PASS.
- Original object and package preservation: PASS.

Observed local SHA-256:

    b843ebd6227c3fadd8b091202800936ed506ddedf20e83b60e010a99bfcf03ea

The observed compiler-generated file size and checksum
are specific to the local compiler output.

## Independent CLI Regression

The Python regression parses the serialized container
independently of the C container reader.

It verifies package identities, global section
assignment, section types, sizes and payload bytes.

| Category | Passed |
|---|---:|
| Positive controls | 22 |
| Negative controls | 24 |
| Truncated prefixes | 698 |
| File safety checks | 6 |
| Total | 750 |

## Complete Validation

| Category | Passed | Failed |
|---|---:|---:|
| Link Input | 36 | 0 |
| Link Mapping | 28 | 0 |
| Link Names | 28 | 0 |
| Link Container | 29 | 0 |
| Link Binding | 25 | 0 |
| Compiler Pipeline | 25 | 0 |
| Independent CLI Regression | 750 | 0 |
| Total counted checks | 921 | 0 |

Additional results:

- Previous-stage reference artifacts: 177/177 PASS.
- Pre-regression and post-regression comparisons: 354/354 PASS.
- Complete standard regression: PASS.
- AddressSanitizer regression: PASS.
- UndefinedBehaviorSanitizer regression: PASS.
- Leak detection: enabled.
- Sanitizer diagnostic files: 0.
- Standard build restoration: PASS.
- New permanent binary reference artifacts: 0.

The standard and sanitizer regressions repeat the same
counted functional checks. They are not independent totals.

## Reproduce Validation

Run on the owner's local computer:

    make -B all

    make -B check

    ./check_sanitizers.sh

Previous-stage source code and reference artifacts
remain unchanged.

Temporary compiler-generated objects and containers
are created by the Python regression scripts.

## Current Limitations

- Initial Linux x86-64 converter and metadata profiles.
- Single-package source container inputs.
- Mixed metadata byte orders are rejected.
- Shared-section placement and deduplication are deferred.
- Stage 11 converter library export and import modes remain separate.
- General multi-library ELF import conversion remains incomplete.
- Ordinal symbol resolution remains unsupported.
- General ELF relocation coverage remains incomplete.
- Runtime layout and alignment handling remain deferred.
- Runtime relocation application is a separate Stage 14 component.
- Runtime memory mapping is not implemented in Stage 15.
- Runtime memory protection is not implemented in Stage 15.
- Native payload execution is not performed in Stage 15.
- Large real-world application compatibility is not established.

## Development Policy

All compilation and testing must occur on the owner's
local computer.

GitHub Actions builds and tests are prohibited.

Preserve all previous-stage source code, historical
definitions and validated reference artifacts.

## Conclusion

Stage 15 establishes the initial compiler-integrated
multi-module UEEC construction pipeline.

Independent object modules can be converted into UEEC
packages and combined into a single container while
retaining their local section identities.

Named symbol dependencies can be validated across
the resulting packages.

The next engineering stage is the runtime loader.

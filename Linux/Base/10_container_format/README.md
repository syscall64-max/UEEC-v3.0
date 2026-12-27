# Stage 10 — UEEC Container Format

## Status

- Implementation: completed within the documented base scope.
- Local validation: PASS.
- Sanitizer validation: PASS.
- Main baseline: 21e6054.
- Wire version: 1.
- Project generation: UEEC v3.0.

## Objective

Implement the agreed UEEC v3.0 base container format
while preserving the historical UEEC v2.0 functional
principles.

The container implementation is independent of
ELF parsing, IR construction, symbol resolution,
relocation and runtime loading.

See [FORMAT.md](FORMAT.md) for the format specification.

## Wire Structures

| Structure | Wire size |
|---|---:|
| File Header | 10 bytes |
| Package Header | 6 bytes |
| Package Info | 6 bytes |
| Section Header 16 | 6 bytes |
| Section Header 32 | 10 bytes |
| Section Header 64 | 18 bytes |

The file-wide format field selects the integer width.

Both little-endian and big-endian serialization
are supported.

Native C structure layout does not determine
the serialized byte order.

## Implementation Modules

| Module | Responsibility |
|---|---|
| ueec_wire | Binary serialization and decoding |
| ueec_layout | Checked metadata layout calculation |
| ueec_storage | Physical and logical section storage |
| ueec_mapping | Package-local and global section mapping |
| ueec_names | Name tables and indexes |
| ueec_writer | Container validation and serialization |
| ueec_reader | Container parsing and validation |

The ueec_info utility provides read-only inspection.

## Implemented Properties

- File-wide format selection.
- Explicit byte-order-aware serialization.
- Multi-package containers.
- Shared global sections.
- Package-local section numbering.
- Implicit HEADER section.
- Historical section identifiers 0 through 13.
- Length-delimited package names.
- Memory-only UNINIT_DATA, STACK and HEAP sections.
- Independent physical and logical storage sizes.
- Program entry at the beginning of local CODE section 1.
- Checked bounds and integer arithmetic.
- Sequential section iteration.
- Exact binary round-trip for the generated fixtures.

## Reference Artifacts

| Artifact group | Files | Bytes per file |
|---|---:|---:|
| Single-package fixtures | 2 | 72 |
| Multi-package round-trip fixtures | 6 | 256 |
| Total | 8 | |

The reference corpus occupies 1680 bytes.

SHA256SUMS records the independently validated
reference container hashes.

The fixtures contain synthetic payload bytes.
They are not executable program demonstrations.

## Local Validation

| Test program | Passed |
|---|---:|
| File Header serialization | 32 |
| Package Header serialization | 74 |
| Package Info and Section Headers | 188 |
| Container Layout | 14 |
| Section Storage | 21 |
| Global Section Mapping | 17 |
| Name Tables | 27 |
| Writer Plan | 14 |
| Container Writer | 11 |
| Reader Metadata | 124 |
| Container Reader | 176 |
| Multi-Package Round-trip | 198 |
| Total functional checks | 896 |

The additional layout test verifies six structure
sizes and nine compile-time assertions.

Independent validation results:

- Reference containers: PASS (8/8).
- Binary field and reconstruction comparisons: PASS (276/276).
- Malformed input validation: PASS (1896/1896).
- Positive controls: 16.
- Truncated input prefixes: 1680.
- Targeted malformed mutations: 200.
- Previous-stage SHA-256 artifacts: PASS (157/157).
- Reference SHA-256 artifacts: PASS (8/8).
- Regenerated reference SHA-256 artifacts: PASS (8/8).

Total standard counted functional and independent
checks: PASS (3068/3068).

These categories are not a count of unique
independent test cases.

The complete functional regression, independent
binary comparisons and malformed corpus were
also repeated under AddressSanitizer,
UndefinedBehaviorSanitizer and LeakSanitizer.

No sanitizer findings were reported in the
validated test corpus.

## Reproduction

All commands must run on the owner's local computer.

    make all
    make -B check
    make sanitize

Regression and sanitizer builds use temporary
directories for generated reference containers.

The tracked reference files are not overwritten
by the regression targets.

Inspect an existing container with:

    ./ueec_info fixture.le.ueec
    ./ueec_info roundtrip.64.be.ueec

## Implementation Boundaries

- Supported format values: 0, 1 and 2.
- Wider integer encodings: not implemented.
- Unknown section types: rejected.
- Names are length-delimited byte sequences.
- Reader views borrow the original file buffer.
- Writer input and destination storage must not overlap.
- Reader validates a single complete container.
- Trailing file bytes are rejected.
- Writer emits zero-valued padding.
- Reader does not require padding bytes to be zero.
- TLS runtime semantics remain deferred.
- Runtime addresses are not stored in the base format.
- Allocation failure injection: not performed for Stage 10.
- Compiler-generated payload conversion: not implemented.
- Symbol resolution integration: not implemented.
- Relocation application: not implemented.
- Runtime memory mapping: not implemented.
- Target payload execution: NOT RUN.

The test results establish structural correctness
within the experimental scope, not executable
safety or unrestricted format compatibility.

## Next Stage

Stage 11 will introduce ELF-to-UEEC conversion
using the existing Stage 08 ELF parser and Stage 09 IR.

The development objective remains reproduction of
the historical UEEC functionality using
compiler-generated object modules before introducing
advanced features.

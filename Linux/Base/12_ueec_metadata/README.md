# Stage 12 — UEEC Metadata Reader and Validator

## Status

- Project: UEEC v3.0
- Date: 2026-12-27
- Main baseline: 4905e86
- Branch: stage-12-ueec-metadata
- Implementation language: C17.
- Initial metadata validation profile implemented and validated.

## Objective

Read and validate the historical relocation,
export and import representations used by the
Stage 11 ELF-to-UEEC converter.

Preserve the agreed UEEC v3.0 wire format.

## Architecture

    UEEC container
        -> Stage 10 container reader
        -> Package View
        -> Metadata decoders
        -> Reference validator
        -> Integrated package validator
        -> Metadata inspector

Parsing, validation, symbol resolution,
relocation application and runtime loading
remain independent responsibilities.

## Implementation Modules

| Module | Responsibility |
|---|---|
| ueec_meta_status | Metadata diagnostic statuses |
| ueec_reloc_decode | FLAT16 relocation decoding |
| ueec_export_decode | SIMPLE_FLAT16 export decoding |
| ueec_import_decode | Import16 decoding |
| ueec_package_view | Package identity and local section mapping |
| ueec_validate_records | Section references and patch spans |
| ueec_package_validate | Integrated metadata validation |

## Relocation Decoder

The FLAT16 decoder supports:

- Little-endian and big-endian metadata.
- Historical 16-bit relocation entries.
- Independent 16-bit, 32-bit and 64-bit Couple counts.
- Multiple couples and relocation records.
- Structural and bounds validation.

The structural decoder preserves the numeric
relocation type without inferring its meaning.

The initial architecture-aware validator
supports historical ABS64 relocations.

## Export Decoder

The SIMPLE_FLAT16 decoder supports:

- Little-endian and big-endian metadata.
- Resident section references.
- Section-relative symbol offsets.
- Non-owning name views.
- Name bounds validation.
- Sorted export records.
- Duplicate name rejection.

Name offsets are interpreted independently of
the physical ordering of names in the name blob.

Duplicate exported names across different EXPORT
tables in one package are rejected.

## Import Decoder

The historical Import16 decoder supports:

- Multiple libraries.
- Imports by name.
- Imports by ordinal.
- Little-endian and big-endian metadata.
- Section-relative destination slots.
- Library and symbol name bounds validation.
- Duplicate destination rejection.

Temporary slot storage is released after validation.

Names are borrowed views into the source buffer.

## Package View

The Package View provides:

- Package identity and name.
- Original target identifiers.
- Package-local section numbering.
- Global section mapping.
- Section metadata and borrowed payload views.

Local section zero identifies HEADER.

Shared sections are represented without making
additional payload copies.

Multi-package mapping was verified using the
Stage 10 Little Endian and Big Endian fixtures.

## Initial Validation Profile

Architecture-aware metadata validation targets:

- Linux x86-64.
- User-mode packages.
- Unencoded payloads.
- 64-bit pointer slots.
- Historical ABS64 relocation records.

The container byte order is independent of
the target machine-code and data byte order.

An independent Big Endian container test preserves
the original Little Endian x86-64 payload bytes.

## Reference Validation

The validator checks:

- Existing package-local section references.
- Supported resident section types.
- Meaningful logical section bounds.
- Export offsets.
- ABS64 relocation field bounds.
- Section-relative values stored in ABS64 fields.
- Import pointer alignment and slot bounds.
- Duplicate export names.
- Duplicate or overlapping relocation/import slots.

Offsets are checked against data_size rather than
padded section_size.

Within a package, patch overlap is checked using
global section identity.

This is a conservative validation policy and
does not define future runtime aliasing behavior.

## Metadata Inspector

The ueec_metadata_info utility reports:

- Package names.
- Machine and system identifiers.
- Local section counts.
- Relocation records.
- Exported symbols.
- Imported libraries and symbols.
- Validation summaries.

Example:

    ./ueec_metadata_info ../11_elf_to_ueec/mixed.ueec

Exit statuses:

| Status | Meaning |
|---:|---|
| 0 | Validation succeeded |
| 1 | File, structural or metadata error |
| 2 | Unsupported target profile |

An unsupported target is not reported as a
malformed base container.

## Reference Artifacts

Stage 12 reuses preserved Stage 10 and Stage 11
reference containers.

No new permanent binary reference artifacts
are required.

All 177 previous-stage reference artifacts
were verified before and after regression.

## Validation Results

| Category | Passed | Failed |
|---|---:|---:|
| RELOCATION decoder | 26 | 0 |
| EXPORT decoder | 46 | 0 |
| IMPORT decoder | 60 | 0 |
| Package View | 11 | 0 |
| Reference validation | 21 | 0 |
| Integrated package validation | 18 | 0 |
| Positive controls | 7 | 0 |
| Truncated prefixes | 698 | 0 |
| Targeted mutations | 31 | 0 |
| Unsupported profiles | 2 | 0 |
| Total counted checks | 920 | 0 |

These categories are not necessarily independent
test cases.

Additional results:

- Complete standard regression: PASS.
- Previous-stage SHA-256 artifact verification: PASS (177/177).
- Pre-regression and post-regression comparisons: PASS (354/354).
- AddressSanitizer regression: PASS.
- UndefinedBehaviorSanitizer regression: PASS.
- Leak detection: enabled.
- Sanitizer diagnostic files: 0.
- Standard build restoration: PASS.

## Compilation and Testing

Run on the owner's local computer:

    make -B all

    make -B check

    ./check_sanitizers.sh

## Current Limitations

- Architecture-aware validation is limited to the
  initial Linux x86-64 profile.
- FLAT16 relocation decoding only.
- SIMPLE_FLAT16 export decoding only.
- Import format 16 only.
- Ordinal import decoding is supported, but
  ordinal symbol resolution is not implemented.
- Other historical relocation and export designs
  remain deferred.
- Package views borrow immutable container buffers.
- Large-input resource budgets and indexing
  optimizations require further research.
- Symbol resolution is not implemented.
- Runtime relocation application is not implemented.
- Runtime memory allocation and HEADER construction
  are not implemented.
- Payload execution: NOT RUN.

Validation does not establish executable safety
or complete runtime compatibility.

## Development Policy

All compilation and testing must take place
on the owner's local computer.

GitHub Actions builds and tests are prohibited.

Previous-stage source files and historical
reference artifacts must remain unchanged.

## Conclusion

Stage 12 establishes an independent metadata
reading and validation boundary.

The next stage will implement symbol resolution
using validated package and metadata views.

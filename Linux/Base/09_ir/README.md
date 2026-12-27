# Stage 09 — Intermediate Representation

## Objective

Implement and validate an owned, normalized
Intermediate Representation between ELF object
parsing and the future UEEC container format.

This stage establishes a source-independent
in-memory data model while preserving original
ELF architecture-specific metadata.

The initial importer supports ELF ET_REL objects.

See DESIGN.md for the original experimental
design proposal.

## Environment

- Validation date: 2026-12-27
- Operating system: Ubuntu 26.04.1 LTS
- Host architecture: x86-64
- Compiler: GCC 15.2.0
- GNU Binutils: 2.46
- Implementation language: C17
- Main baseline: 39c27f0
- Development branch: stage-09-ir

## Architecture

The processing pipeline is:

    ELF object
        |
        v
    Stage 08 ELF parser
        |
        v
    Stage 09 IR importer
        |
        v
    Owned Intermediate Representation
        |
        v
    Structural and ELF-specific validation
        |
        v
    Future UEEC serialization

Parsing, import, validation, serialization,
symbol resolution, relocation application
and runtime loading remain independent.

The native C structures do not define the
future UEEC binary container format.

## Implementation Modules

| Module | Responsibility |
|---|---|
| ir_target | Normalized target metadata |
| ir_source | Original source object metadata |
| ir_payload | Owned payload and logical storage |
| ir_section | Section representation |
| ir_symbol | Symbol representation |
| ir_relocation | Deferred relocation representation |
| ir_module | Module ownership and collections |
| ir_validate | Generic structural validation |
| ir_elf_validate | ELF-specific consistency validation |
| ir_elf_import | ELF-to-IR conversion |

Shared status and name declarations are provided
through ir_status.h and ir_name.h.

## Target Metadata

The target representation distinguishes:

- Instruction set architecture.
- Data byte order.
- Instruction byte order.
- Operating system.
- ABI.
- Calling convention.
- Data model.
- Pointer width.
- Address width.

The importer preserves ELF machine identifiers,
class, encoding, OS/ABI, ABI version and flags.

Architecture and ELF class are not treated
as interchangeable properties.

For example, the x32 ABI uses the x86-64
instruction set with an ELF32 object format.

Unestablished target properties remain unknown.

The importer does not infer complete ABI
compatibility from ELF identification alone.

## Module and Entity Identity

Each imported object is represented by an
independent IR module.

Sections, symbols and relocations have nonzero
module-local identifiers.

Source section indices are preserved separately.

Source symbol identity consists of the original
symbol table index and symbol record index.

Source relocation identity consists of the
relocation table index and record index.

Section identifiers are assigned deterministically
from the source section index.

Symbol and relocation identifiers are assigned
in import order.

Names are not used as entity identities.

Source symbol index zero is preserved as a valid
source record with its own nonzero IR identifier.

## Section Representation

The IR preserves original section metadata,
including:

- Name offset.
- Section type.
- Section flags.
- Address.
- File offset.
- Size.
- Alignment.
- Link and information fields.
- Entry size.

Normalized section categories distinguish
inactive, code, read-only data, writable data,
BSS, metadata and other sections.

Section categories and attributes do not
define final runtime mapping permissions.

## Payload Representation

| Kind | Meaning |
|---|---|
| NONE | No associated payload |
| FILE | Owned file-backed bytes |
| ZERO_FILL | Logical zero-initialized storage |

File-backed bytes are copied into IR-owned memory.

ZERO_FILL preserves logical storage size without
allocating the corresponding runtime storage.

Section and symbol names are independently owned.

An empty name and an unavailable name are distinct.

The original source file buffer may be released
after successful import.

## Symbol Representation

Symbol records preserve:

- Source symbol table identity.
- Source record index.
- Name and name offset.
- Binding and symbol type.
- Visibility.
- Value and size.
- Associated section identity.
- Original source information fields.

Undefined, section-relative, absolute, common
and reserved symbol states remain distinct.

Importing symbols does not resolve references
across independent modules.

Common symbol values are not interpreted as
ordinary section-relative addresses.

## Relocation Representation

Relocation records preserve:

- Source relocation table identity.
- Source record index.
- Target section identity.
- Referenced symbol identity.
- Source symbol table identity.
- Section-relative relocation offset.
- Original relocation identifier.
- Architecture-specific namespace.
- Original source information.
- Addend representation.

REL and RELA records remain distinct.

RELA records preserve explicit signed addends.

REL records retain unresolved implicit addends.

The importer does not infer architecture-specific
relocation field widths.

Unknown field widths are represented by zero.

Multiple relocation records at the same offset
remain representable.

Original relocation record order is preserved.

No relocation calculation or application takes
place during IR construction.

## Memory Ownership

The module owns all successfully imported entities,
names and file-backed payloads.

Ownership is transferred only after successful
collection insertion.

Failed construction releases partial resources.

Failed import leaves the output slot unchanged.

The output slot must initially contain NULL.

Module destruction releases owned resources
and clears the caller's module pointer.

## Experimental Resource Limits

| Resource | Limit |
|---|---:|
| Input ELF file size | 64 MiB |
| Individual file-backed payload | 64 MiB |
| File-backed payload per module | 128 MiB |
| Sections per module | 4096 |
| Symbols per module | 16384 |
| Relocations per module | 16384 |
| Individual imported name | 4096 bytes |
| Aggregate symbol name storage | 16 MiB |

These limits belong to the experimental
implementation, not the future UEEC specification.

Logical ZERO_FILL storage is not constrained
by the file-backed payload limit.

Integer overflow and collection limits are
checked separately.

## Validation

The generic IR validator checks:

- Entity identity consistency.
- Module-local references.
- Payload consistency.
- Collection bounds.
- Alignment representation.
- Memory accounting.
- Integer overflow conditions.

The ELF-specific validator additionally checks
consistency between normalized entities and
their preserved source metadata.

It verifies source section relationships,
symbol records, relocation records and raw
table payload consistency.

Structural validation does not establish
runtime compatibility or executable safety.

## Import Interfaces

The importer exposes three progressive interfaces:

- ueec_ir_import_elf_sections
- ueec_ir_import_elf_symbols
- ueec_ir_import_elf_module

The first imports module and section information.

The second additionally imports symbols.

The third imports the complete supported module,
including relocation records.

Import diagnostics retain the failure phase,
IR status, underlying ELF status and applicable
source record identities.

## Validated Target Profiles

| Target | ELF class | Data byte order |
|---|---|---|
| x86-64 | ELF64 | Little endian |
| i386 | ELF32 | Little endian |
| x32 | ELF32 | Little endian |
| AArch64 | ELF64 | Little endian |
| AArch64 BE | ELF64 | Big endian |
| ARMv7 | ELF32 | Little endian |
| RISC-V 64 | ELF64 | Little endian |
| RISC-V 32 | ELF32 | Little endian |

These profiles describe the validated reference
corpus and do not establish runtime support.

## Experimental Corpus

| Source stage | ELF ET_REL objects |
|---|---:|
| Stage 01 | 2 |
| Stage 02 | 2 |
| Stage 03 | 2 |
| Stage 04 | 2 |
| Stage 06 | 3 |
| Stage 07 | 38 |
| Total | 49 |

Nine ET_EXEC files from Stages 05 and 06
were additionally tested for rejection.

## Corpus Results

| Property | Result |
|---|---:|
| Imported objects | 49 |
| Target profiles | 8 |
| Sections | 511 |
| Symbols | 399 |
| Relocations | 50 |
| Explicit addends | 43 |
| Implicit addends | 7 |
| File-backed payload bytes | 19908 |
| Logical zero-fill bytes | 40960 |
| Total logical storage bytes | 60868 |

The logical storage statistics do not measure
total process memory consumption.

The independently owned IR was validated
after releasing the original ELF input buffers.

## Independent Verification

The ir_info utility reports imported module
metadata and collection statistics.

The check_ir_corpus.py script independently
decodes ELF metadata using Python struct.

The script compares 23 fields for each of
the 49 input objects.

All 1127 independent field comparisons passed.

Separate corpus tests compare individual
section, symbol and relocation records,
names and payload bytes against Stage 08.

## Standard Test Programs

| Test program | Passed |
|---|---:|
| test_ir_target | 24 |
| test_ir_module | 32 |
| test_ir_payload | 27 |
| test_ir_section | 40 |
| test_ir_module_sections | 27 |
| test_ir_symbol | 37 |
| test_ir_module_symbols | 33 |
| test_ir_relocation | 40 |
| test_ir_module_relocations | 44 |
| test_ir_lifecycle | 51 |
| test_ir_resource_limits | 10 |
| test_ir_validate_sections | 20 |
| test_ir_validate_graph | 33 |
| test_ir_validate_elf_sections | 28 |
| test_ir_validate_elf_symbols | 29 |
| test_ir_validate_elf_relocations | 29 |
| test_ir_import_sections | 23 |
| test_ir_import_symbols | 23 |
| test_ir_import_relocations | 27 |
| test_ir_import_lifecycle | 799 |
| test_ir_import_malformed | 80 |
| Total | 1456 |

All standard test groups passed.

## Allocation Failure Testing

Synthetic module construction was tested with
45 individually injected allocation failures.

Complete ELF-to-IR import was tested using
ten representative ELF objects.

A total of 779 importer allocation failure
points were tested independently.

All tested allocation failures were handled
without retaining tracked allocation blocks.

Successful reconstruction and reimport were
verified after the injected failures.

Allocation wrapping observes allocations routed
through the tested allocation interfaces.

## Malformed Input Testing

Malformed importer validation covered:

- Eight target profiles.
- 10172 truncated input prefixes.
- 64 targeted binary mutations.
- Successful reimport of original objects.
- Resource release after rejected imports.

These checks are included in the 80 reported
malformed importer test groups.

The original reference artifacts were not modified.

This experimental coverage does not constitute
an exhaustive proof of parser security.

## Sanitizer Validation

All 21 standard test programs were rebuilt with:

- AddressSanitizer.
- UndefinedBehaviorSanitizer.
- LeakSanitizer.

All 1456 standard test groups passed.

The sanitized corpus additionally passed
49 ET_REL imports and nine ET_EXEC rejections.

No sanitizer errors were reported during
the recorded test runs.

Sanitizer runs repeat the standard test cases
and are reported separately.

## Reproducible Build

Run on the owner's local computer.

Build all test programs and the inspection utility:

    make

Force a complete regression rebuild:

    make -B check

Verify previous-stage reference artifacts:

    make verify-inputs

Run sanitizer validation:

    make sanitizer

Inspect an individual imported object:

    ./ir_info ../07_multi_architecture/reloc.aarch64.o

Remove locally generated build products:

    make clean

The Makefile disables implicit build rules.

Compiled intermediate objects are isolated
inside the Stage 09 build directory.

Previous-stage sources and reference artifacts
remain independent and unchanged.

## Verification Record

| Verification | Result |
|---|---|
| Standard test programs | PASS (21/21) |
| Standard test groups | PASS (1456/1456) |
| ET_REL corpus import | PASS (49/49) |
| ET_EXEC corpus rejection | PASS (9/9) |
| Independent field comparisons | PASS (1127/1127) |
| Synthetic allocation failure points | PASS (45/45) |
| Importer allocation failure points | PASS (779/779) |
| Truncated input prefixes | PASS (10172/10172) |
| Targeted malformed mutations | PASS (64/64) |
| Tracked live allocation blocks | 0 |
| Sanitizer standard test groups | PASS (1456/1456) |
| Sanitized ET_REL corpus | PASS (49/49) |
| Sanitized ET_EXEC rejection | PASS (9/9) |
| Previous-stage SHA-256 checks | PASS (157/157) |
| Complete regression rebuild | PASS |
| Previous-stage tracked modifications | None |

The categories overlap where a test group
contains multiple individual checks.

They must not be added together as a count
of unique independent tests.

All compilation and functional validation were
performed on the owner's local computer.

## Current Limitations

The experimental importer does not support:

- ET_EXEC or ET_DYN import.
- Extended ELF section numbering.
- Extended symbol section indices.
- Compressed sections.
- RELR tables.
- COFF or PE object files.
- Complete architecture-specific relocation semantics.
- Automatic decoding of implicit REL addends.
- Automatic global symbol resolution.
- Automatic section placement.
- Relocation application.
- Dynamic linking.
- Runtime memory mapping.
- Target payload execution.

Lookup and validation use bounded experimental
collections rather than a production-scale
linker indexing architecture.

The final UEEC serialization format has
not been defined.

## Implications for UEEC

The experimental results support preserving:

- Architecture and target configuration metadata.
- Independent module identities.
- Section identities and attributes.
- Logical and file-backed storage sizes.
- Symbol table and symbol record identities.
- Relocation namespaces.
- Explicit and implicit addend representations.
- Alignment and byte-order requirements.
- Resource and arithmetic limits.

The future container must not depend on
native host C structure layout.

These findings are requirements candidates
rather than a finalized binary specification.

## Conclusion

Stage 09 establishes a validated Intermediate
Representation between ELF parsing and future
UEEC container serialization.

The implementation imports all 49 ET_REL
reference objects from the existing research
corpus across eight target configurations.

The validated module representation provides
a foundation for the next experimental phase:
Stage 10 — UEEC Container Format.

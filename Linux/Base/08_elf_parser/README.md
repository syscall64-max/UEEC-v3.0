# Stage 08 — Multi-Architecture ELF Parser

## Objective

Implement and validate a modular ELF parser as the
input-processing foundation for the future UEEC
conversion toolchain.

The parser operates on binary ELF data independently
of the target instruction set.

This stage focuses on static parsing and validation,
not relocation application or executable loading.

## Environment

- Validation date: 2026-12-27
- Operating system: Ubuntu 26.04.1 LTS
- Host architecture: x86-64
- Compiler: GCC 15.2.0
- GNU Binutils: 2.46
- Implementation language: C17
- Main baseline: 31ef62b
- Branch: stage-08-elf-parser

## Architecture

The parser consists of seven functional modules
and a shared byte-decoding helper.

| Module | Responsibility |
|---|---|
| elf_ident | ELF identification |
| elf_header | ELF header decoding |
| elf_section | Section header table parsing |
| elf_string | String table access |
| elf_payload | Section payload access |
| elf_symbol | Symbol table parsing |
| elf_relocation | REL and RELA parsing |
| elf_bytes.h | Endian-aware integer decoding |

The integrated elf_inspect utility combines all
seven parser modules.

The implementation does not cast binary input
directly to host-native ELF structures.

Integer fields are decoded explicitly according
to ELF class and data encoding.

Architecture-specific relocation identifiers are
preserved without applying relocation calculations.

## Supported ELF Representations

- ELF32.
- ELF64.
- Little-endian encoding.
- Big-endian encoding.
- Section-based parsing of ET_REL and ET_EXEC files.

The ELF class, machine identifier and ABI-related
metadata are treated as separate properties.

The parser does not translate target machine code
into another instruction set.

## Target Profiles

| Profile | ELF class | Byte order | Integrated files |
|---|---|---|---:|
| x86-64 | ELF64 | Little endian | 25 |
| i386 | ELF32 | Little endian | 5 |
| x32 | ELF32 | Little endian | 5 |
| AArch64 LE | ELF64 | Little endian | 5 |
| AArch64 BE | ELF64 | Big endian | 3 |
| ARMv7 | ELF32 | Little endian | 5 |
| RISC-V 64 | ELF64 | Little endian | 5 |
| RISC-V 32 | ELF32 | Little endian | 5 |
| Total | | | 58 |

These profiles describe the reference corpus.
They do not establish runtime support for all
eight target configurations.

## ELF Identification

The identification module validates:

- ELF magic bytes.
- ELF class.
- Data encoding.
- Identification version.
- Minimum identification length.

OS/ABI and ABI version fields are preserved.

No operating-system compatibility policy is
enforced at this stage.

## ELF Header

The header module normalizes ELF32 and ELF64
header fields into a common representation.

It validates the header version and header size.

Program header metadata is decoded, but program
header entries are not parsed or validated.

## Section Header Tables

The section module decodes:

- Section name offset.
- Section type.
- Section flags.
- Virtual address.
- File offset.
- Section size.
- Link and information fields.
- Alignment.
- Entry size.

Section table bounds and section indices are checked.

Extended section numbering is explicitly unsupported.

Section metadata and section payload validation
are handled separately.

## String Tables

The string module provides bounded access to
ELF string tables and section names.

String views refer to the original input buffer.

The caller must retain the input buffer for the
lifetime of those views.

String table bounds, offsets and termination are
validated before returning a string view.

## Section Payloads

Section payloads are represented using three kinds:

| Kind | Meaning |
|---|---|
| NONE | Inactive section without a payload |
| FILE | File-backed section data |
| ZERO_FILL | Logical zero-initialized storage |

SHT_NOBITS sections do not require corresponding
payload bytes in the ELF file.

Their logical sizes are preserved without allocating
or initializing the corresponding runtime memory.

Compressed sections are not supported.

## Symbol Tables

The symbol module supports structural parsing of:

- SHT_SYMTAB.
- SHT_DYNSYM.

Symbol records preserve:

- Name offset.
- Symbol information.
- Visibility-related information.
- Section index.
- Symbol value.
- Symbol size.

Undefined, absolute and common section identifiers
are preserved.

Extended symbol section indices are unsupported.

Symbol name access is performed through the
corresponding linked string table.

Dynamic symbol table handling was tested with
synthetic inputs.

Full dynamic linking and symbol resolution are
outside the scope of this stage.

## Relocation Tables

The relocation module parses both REL and RELA
records in ELF32 and ELF64 representations.

| Format | ELF32 entry size | ELF64 entry size |
|---|---:|---:|
| REL | 8 bytes | 16 bytes |
| RELA | 12 bytes | 24 bytes |

The normalized relocation record preserves:

- Relocation offset.
- Raw relocation information.
- Symbol index.
- Architecture-specific relocation type.
- Explicit addend availability.
- Signed explicit addend.

RELA addends are decoded explicitly.

REL records are recognized without extracting
implicit addends from the target payload.

Relocation table linkage and referenced symbol
indices are validated.

Relocation application is not performed.

## Integrated Inspection

The elf_inspect utility combines identification,
header decoding, section traversal, section names,
payload inspection, symbol tables and relocations.

The integrated utility limits input files to
64 MiB.

It performs static inspection without executing
the inspected machine code.

The integrated corpus contains:

- 49 ET_REL files.
- 9 ET_EXEC files.
- 58 files in total.

## Integrated Experimental Results

| Property | Observed count |
|---|---:|
| Sections | 573 |
| Section names | 573 |
| Section name bytes | 4183 |
| Inactive sections | 58 |
| File-backed sections | 464 |
| Zero-fill sections | 51 |
| File-backed payload bytes | 22972 |
| Logical zero-fill bytes | 49152 |
| Symbol tables | 58 |
| Symbols | 461 |
| Symbol name bytes | 2527 |
| REL tables | 4 |
| RELA tables | 21 |
| REL records | 7 |
| RELA records | 43 |
| Total relocation records | 50 |

Payload byte counts are aggregate section sizes,
not unique file-byte counts or allocated memory sizes.

## Unit Tests

| Module | Passed | Total |
|---|---:|---:|
| Identification | 36 | 36 |
| ELF header | 246 | 246 |
| Section headers | 80 | 80 |
| String tables | 112 | 112 |
| Section payloads | 94 | 94 |
| Symbols | 150 | 150 |
| Relocations | 224 | 224 |
| Total | 942 | 942 |

The synthetic tests cover both ELF classes,
both byte orders and selected invalid inputs.

## Reference Comparisons

Reference comparisons reuse experimental artifacts
from the previous research stages.

Independent Python binary decoding, GNU readelf
output and previously extracted binary payloads
are used where applicable.

| Validation | Passed | Total |
|---|---:|---:|
| Identification | 38 | 38 |
| Header | 47 | 47 |
| Section headers | 48 | 48 |
| String tables | 48 | 48 |
| Section payloads | 48 | 48 |
| Symbol tables | 53 | 53 |
| Relocation tables | 58 | 58 |
| Integrated inspection | 58 | 58 |
| Total | 398 | 398 |

Additional detailed comparison results:

- Section headers: 470 sections and 4700 fields.
- Section names: 470 names and 3416 name bytes.
- Payload comparison: 470 sections.
- Reference binary payloads: 74.
- Symbol comparison: 53 tables and 436 symbols.
- Symbol fields compared: 4360.
- Relocations: 25 tables and 50 records.
- Integrated inspection: 58 files.

The same reference files may participate in
multiple independent validation procedures.

## Malformed ELF Validation

Eight target profiles were tested using temporary
modified copies of existing reference objects.

Original reference artifacts were not modified.

Each profile was subjected to:

- One unmodified positive control.
- 49 malformed ELF test cases.

| Profile | Positive | Negative | Passed |
|---|---:|---:|---:|
| x86-64 | 1 | 49 | 50 |
| i386 | 1 | 49 | 50 |
| x32 | 1 | 49 | 50 |
| AArch64 LE | 1 | 49 | 50 |
| AArch64 BE | 1 | 49 | 50 |
| ARMv7 | 1 | 49 | 50 |
| RISC-V 64 | 1 | 49 | 50 |
| RISC-V 32 | 1 | 49 | 50 |
| Total | 8 | 392 | 400 |

Malformed input categories include:

- Invalid identification bytes.
- Truncated headers.
- Invalid section table metadata.
- Out-of-bounds table offsets.
- Invalid section names.
- Invalid string tables.
- Invalid payload boundaries.
- Invalid symbol tables.
- Invalid symbol indices.
- Invalid relocation table metadata.
- Invalid relocation symbol references.
- Unsupported extended indices.
- Unsupported compressed sections.

The checks verify expected rejection behavior
for the tested mutations.

They do not constitute an exhaustive proof of
correctness or memory safety.

## Previous-Stage Integrity

All existing research artifact manifests from
Stages 01 through 07 were verified.

| Stage | SHA-256 checks |
|---|---:|
| Stage 01 | 6 |
| Stage 02 | 6 |
| Stage 03 | 4 |
| Stage 04 | 6 |
| Stage 05 | 24 |
| Stage 06 | 11 |
| Stage 07 | 100 |
| Total | 157 |

All 157 comparisons passed.

No previous-stage tracked artifacts were modified.

## Final Validation

| Validation category | Passed | Total |
|---|---:|---:|
| Unit tests | 942 | 942 |
| Reference comparisons | 398 | 398 |
| Malformed input and control tests | 400 | 400 |
| Parser validation subtotal | 1740 | 1740 |
| Previous-stage SHA-256 checks | 157 | 157 |
| Total counted checks | 1897 | 1897 |

All 15 parser and test executables were rebuilt
successfully with strict compiler warnings enabled.

The total counts represent test cases, file-level
comparisons and checksum checks, rather than
distinct files or individual decoded fields.

Final build result:

    Stage 08 ELF parser validation: PASS

## Reproducible Build

All compilation and functional testing must be
performed on the owner's local computer.

Build all utilities:

    make all

Run all validation procedures:

    make -B check

Run unit tests:

    make unit-check

Run reference and malformed input comparisons:

    make reference-check

Verify previous-stage artifacts:

    make verify-inputs

Inspect an existing object file:

    ./elf_inspect ../07_multi_architecture/storage.aarch64_be.o

Preview build commands without executing them:

    make -B -n check

Remove generated parser and test executables:

    make clean

Generated executables are excluded from Git.

The clean target does not remove source files or
previous-stage research artifacts.

Cloud compilation, cloud testing and automated
GitHub Actions builds are prohibited by the
project's local-only development policy.

## Current Limitations

- Program header table parsing is not implemented.
- Extended ELF numbering is not supported.
- SHN_XINDEX resolution is not implemented.
- Compressed section decoding is not implemented.
- REL implicit addend extraction is not implemented.
- RELR parsing is not implemented.
- Full ELF semantic validation is not implemented.
- Automatic symbol resolution is not implemented.
- Relocation application is not implemented here.
- Dynamic linking is not implemented.
- Runtime mapping and payload execution were not tested.
- Exhaustive fuzzing and sanitizer validation have
  not been established by this experimental record.

The Stage 05 relocation engine and Stage 06 symbol
resolver remain independent research modules.

## Implications for UEEC

The parser establishes a structured input boundary
between ELF files and the future UEEC toolchain.

The following information can be extracted without
executing target machine code:

- ELF identification and architecture metadata.
- Section identities and attributes.
- Section payloads and logical storage sizes.
- Symbol definitions and references.
- Relocation records and explicit addends.

This information provides the basis for developing
a normalized Intermediate Representation.

The IR must preserve architecture-specific and
ABI-specific information without treating every
ELF representation as semantically identical.

No final UEEC container format is defined here.

## Next Stage

Stage 09 — Intermediate Representation (IR).

The next stage will investigate a common internal
representation of parsed modules, sections, symbols
and relocations.

ELF parsing, IR construction, container serialization,
symbol resolution, relocation and runtime loading
will remain separate architectural responsibilities.

## Conclusion

Stage 08 demonstrates reproducible static ELF
parsing across eight target configurations.

The validated parser provides the foundation for
the next phase of UEEC toolchain development.

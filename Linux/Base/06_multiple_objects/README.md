# Stage 06 — Multiple Object Modules and Symbol Resolution

## Objective

Investigate linking between independently compiled
ELF object modules.

Implement a minimal symbol resolver and integrate it
with the relocation engine developed in Stage 05.

Validate the resulting machine code against GNU ld.

## Environment

- Date: 2026-12-23
- Operating system: Ubuntu 26.04.1 LTS
- Architecture: x86-64
- Byte order: Little endian
- Compiler: GCC 15.2.0
- Linker: GNU ld 2.46
- Implementation language: GNU C11
- Object format: ELF64 ET_REL

## Experimental Architecture

Three independent C source files are compiled separately.

| Module | Defines | References |
|---|---|---|
| main.o | experiment_entry | add, multiply |
| add.o | add | None |
| multiply.o | multiply | None |

The shared functions.h header declares the
function interfaces.

The expected mathematical result of experiment_entry
is (10 + 10) * 2 + 2 = 42.

The linked machine-code payload was not executed.

## Object Analysis

| Property | main.o | add.o | multiply.o |
|---|---:|---:|---:|
| ELF size | 1072 | 840 | 856 |
| CODE size | 41 | 5 | 8 |
| CODE alignment | 16 | 16 | 16 |
| Section headers | 10 | 9 | 9 |
| Symbol table entries | 5 | 3 | 3 |
| Defined function symbols | 1 | 1 | 1 |
| Undefined global symbols | 2 | 0 | 0 |
| Relocation entries | 2 | 0 | 0 |

Sizes and alignments are expressed in bytes.

- Total ELF object size: 2768 bytes.
- Total machine-code payload: 54 bytes.

The machine-code payload does not represent a complete
executable container.

## Address Layout

The reference layout is defined in modules.layout.ld.

| Symbol | Section | Address | Size |
|---|---|---|---:|
| add | .text.add | 0x401000 | 5 |
| experiment_entry | .text.main | 0x402000 | 41 |
| multiply | .text.multiply | 0x403000 | 8 |

This layout produces one negative and one positive
PC-relative call displacement.

## GNU ld Reference

- Reference ELF size: 13032 bytes.
- ELF type: ET_EXEC.
- Program headers: 2.
- Section headers: 7.
- Symbol table entries: 7.
- Entry-point address: 0x402000.
- Remaining relocation entries: 0.

The reference ELF is a static research artifact.

Its entry point is a normal C function rather than
an independent Linux process startup routine.

## Relocation Analysis

| Property | First call | Second call |
|---|---|---|
| Symbol | add | multiply |
| Symbol index | 3 | 4 |
| Relocation type | R_X86_64_PLT32 | R_X86_64_PLT32 |
| Type identifier | 4 | 4 |
| Patch offset | 0x0F | 0x1C |
| Addend | -4 | -4 |
| Target address | 0x401000 | 0x403000 |
| Displacement | -4115 | 4064 |
| Encoded bytes | ED EF FF FF | E0 0F 00 00 |

Both calculated relocations match the GNU ld
reference output.

## Symbol Resolver

The symbol resolver consists of:

- symbol_resolver.h
- symbol_resolver.c

Each experimental symbol definition contains:

- Symbol name.
- Section base address.
- Section-relative offset.

The resolver performs a linear name lookup.

The resolved address is calculated as:

    address = section_address + section_offset

The resolver returns an explicit status value:

| Status | Meaning |
|---|---|
| UEEC_SYMBOL_OK | Resolution successful |
| UEEC_SYMBOL_NOT_FOUND | Requested symbol missing |
| UEEC_SYMBOL_DUPLICATE | Multiple matching definitions |
| UEEC_SYMBOL_INVALID | Invalid input |
| UEEC_SYMBOL_OVERFLOW | Address arithmetic overflow |

Failed resolution operations leave the output
address unchanged.

The implementation is restricted to a simplified
strong global symbol model.

It checks duplication and address overflow for
the requested symbol, not all symbol definitions
independently.

## Relocation Engine Integration

The demonstration program demo_link.c uses
the original Stage 05 relocation implementation.

No previous-stage source modifications are required.

Symbol resolution and relocation application
are separate operations.

The symbol resolver supplies the resolved target
address to ueec_relocate32.

The demonstration applies two PLT32 relocations
using statically resolved direct call targets.

Symbol definitions, relocation records and section
addresses are currently described manually.

## Binary Comparison

| Comparison | Bytes | Result |
|---|---:|---|
| main.reference.bin / main.ueec.bin | 41 | PASS |
| add.text.bin / add.reference.bin | 5 | PASS |
| multiply.text.bin / multiply.reference.bin | 8 | PASS |

All 54 compared bytes match the GNU ld reference.

The two helper sections are unchanged by linking.

The SHA-256 checksum of both relocated main
machine-code files is:

    fc286a11b20557d86066d1494efe3610e752c148e7b17b64f9c2b26c299a6303

The main.ueec.bin file is experimental relocated
machine code, not a finalized UEEC container.

## Symbol Resolver Tests

| Test category | Passed | Total |
|---|---:|---:|
| Successful resolution | 7 | 7 |
| Missing symbols | 5 | 5 |
| Duplicate definitions | 2 | 2 |
| Invalid inputs and overflow | 7 | 7 |
| Total | 21 | 21 |

The tests also verify output address preservation
when an individual resolution operation fails.

## GNU ld Negative Tests

The check_link_failures.sh script verifies:

- Undefined reference rejection.
- Duplicate strong definition rejection.

Both tests verify the expected diagnostic category
and the linker failure status.

| Error category | GNU ld | UEEC Resolver |
|---|---|---|
| Missing symbol | Rejected | Rejected |
| Duplicate strong definition | Rejected | Rejected |

The GNU ld tests and UEEC resolver tests validate
corresponding error categories independently.

They do not establish complete linker equivalence.

## Reproducible Build

Perform all compilation and verification locally.

    make -B check

Verify Stage 05 reference artifacts:

    make verify-inputs

Inspect ELF structures and machine code:

    make analysis

The Makefile disables implicit compilation rules.

Previous-stage sources are reused without alteration.

Generated demonstration and test executables are
excluded from Git.

The clean target removes only generated helper
executables, preserving research reference artifacts.

## Verification Record

| Verification | Result |
|---|---|
| Symbol Resolver tests | PASS (21/21) |
| Stage 05 relocation regression | PASS (31/31) |
| GNU ld negative tests | PASS (2/2) |
| Machine-code comparisons | PASS (3/3) |
| Stage 06 rebuild SHA-256 | PASS (11/11) |
| Stage 05 artifact SHA-256 | PASS (24/24) |
| Total checks | PASS (92/92) |
| Previous-stage tracked modifications | None |

All compilation and empirical verification were
performed exclusively on the owner's local computer.

The demonstration and test executables were executed.
The reference ELF and relocated research payloads
were not executed.

## Limitations

The current experiment does not implement:

- Automatic ELF parsing.
- Automatic symbol or relocation table extraction.
- Automatic section placement.
- Weak symbol resolution.
- Complete local and global symbol scope handling.
- Full-table duplicate validation.
- Dynamic linking and PLT construction.
- Runtime memory allocation.
- Executable payload loading.
- Finalized UEEC container serialization.

The example arithmetic functions are intended
for the small experimental input values.

## Implications for UEEC

Potential format requirements include:

- Independent object module identities.
- Defined and undefined symbols.
- Symbol names and section-relative values.
- Explicit section and module references.
- Symbol resolution policies.
- Cross-module relocation records.
- Deterministic section placement.
- Independent architecture-specific relocation engines.

These requirements remain experimental.

## Conclusion

The experiment establishes a minimal symbol resolver
and demonstrates its integration with the existing
x86-64 relocation engine.

The resulting relocated code matches GNU ld for
the supported experimental case.

This provides a foundation for future automatic
object parsing and multi-module linking.

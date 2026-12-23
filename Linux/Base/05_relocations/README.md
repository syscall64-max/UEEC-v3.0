# Stage 05 — ELF Relocation Engine and Binary Validation

## Objective

Implement and validate a minimal x86-64 relocation engine
against GNU ld reference outputs.

Investigate absolute addressing, PC-relative addressing,
statically resolved function calls, relocation overflow
and buffer boundary validation.

## Environment

- Date: 2026-12-23
- Operating system: Ubuntu 26.04.1 LTS
- Architecture: x86-64
- Byte order: Little endian
- Compiler: GCC 15.2.0
- Linker: GNU ld 2.46
- Implementation language: GNU C11

## Input Artifacts

This experiment reuses verified artifacts from:

- Stage 01 — Read-only data.
- Stage 02 — Initialized writable data.
- Stage 03 — Zero-initialized storage.
- Stage 04 — Functions and symbol tables.

Previous experimental artifacts must remain unchanged.

## Relocation Engine

The relocation engine is implemented in reloc32.c
and exposed through reloc32.h.

Supported relocation types:

| ID | Type | Formula | Encoding |
|---:|---|---|---|
| 2 | R_X86_64_PC32 | S + A - P | Signed 32-bit |
| 4 | R_X86_64_PLT32 | L + A - P | Signed 32-bit |
| 10 | R_X86_64_32 | S + A | Unsigned 32-bit |

Where:

- S: Resolved symbol address.
- A: Explicit signed addend.
- P: Address of the relocation field.
- L: Resolved PLT or call target address.

The PLT32 implementation is restricted to statically
resolved direct call targets supplied by the caller.

Dynamic PLT construction and symbol interposition
are not implemented.

The engine uses the GNU __int128 extension for
intermediate arithmetic and explicitly encodes
the result in little-endian byte order.

## Address Layout

Data relocation experiments use:

| Section | Address |
|---|---|
| .text | 0x401000 |
| .rodata / .data / .bss | 0x402000 |

The function-section experiment uses:

| Section | Address |
|---|---|
| .text.local_add | 0x401000 |
| .text.global_double | 0x402000 |
| .text.experiment_entry | 0x403000 |

The modular layout is defined in functions.layout.ld.

## Experimental Results

| Experiment | ELF size | Compared code size | Relocations | Comparison |
|---|---:|---:|---:|---|
| Write absolute | 8952 | 29 | 1 | PASS |
| Write relative | 8952 | 31 | 1 | PASS |
| Data absolute | 8944 | 36 | 2 | PASS |
| Data relative | 8944 | 38 | 2 | PASS |
| BSS absolute | 4880 | 36 | 2 | PASS |
| BSS relative | 4880 | 38 | 2 | PASS |
| Functions monolithic | 4904 | 68 | 1 | PASS |
| Functions modular | 13040 | 36 | 2 | PASS |

All sizes are expressed in bytes.

The modular function comparison covers the relocated
experiment_entry section. The two helper function
sections were examined separately in Stage 04.

A total of 13 relocation operations were applied
across eight reference comparisons.

All compared machine-code bytes matched GNU ld.

The linked reference files use fixed addresses,
including those generated from PIE-compiled objects.

## Function Call Relocations

| Organization | Type | Field offset | Encoded bytes |
|---|---|---|---|
| Monolithic | PLT32 | 0x37 | D5 FF FF FF |
| Modular | PC32 | 0x0F | ED DF FF FF |
| Modular | PLT32 | 0x17 | E5 EF FF FF |

The monolithic local function call was already
resolved in the original object file.

## Safety Validation

The relocation engine validates:

- Non-null destination buffer.
- Relocation field bounds within the buffer.
- Supported relocation type.
- Unsigned 32-bit representability.
- Signed 32-bit representability.
- Intermediate arithmetic overflow resistance.
- Entire four-byte relocation address range.

Failed individual relocation operations leave
the destination buffer unchanged.

The initial boundary test identified a missing
validation of the relocation field end address.

The issue was corrected by validating that the
complete four-byte field fits within the
unsigned 64-bit address range.

| Test category | Passed | Total |
|---|---:|---:|
| Absolute relocations | 7 | 7 |
| PC-relative relocations | 8 | 8 |
| Statically resolved PLT32 | 6 | 6 |
| Buffer and address safety | 10 | 10 |
| Total | 31 | 31 |

These checks do not establish that addresses are
mapped, canonical or accessible at runtime.

Atomic rollback across multiple relocation
operations is not implemented.

## Reproducible Build

Run on the owner's local computer:

    make -B check

Verify previous-stage input artifacts:

    make verify-inputs

Inspect linked reference files:

    make analysis

The build disables implicit compilation rules.

Previous-stage objects are read-only research
inputs from the perspective of this experiment.

The initial Makefile contained an automation error
that affected the Stage 01 write.o working-tree copy.

The original artifact was restored from Git and
its SHA-256 checksum was verified.

The Makefile was corrected, reviewed using a dry
run and successfully validated through a full rebuild.

No previous-stage tracked files remained modified.

## Reference Artifacts

The SHA256SUMS manifest covers:

- 8 GNU ld reference ELF files.
- 8 extracted reference machine-code files.
- 8 UEEC-relocated machine-code files.

Total: 24 reference artifacts.

The generated demonstration and test executables
are excluded from Git and can be rebuilt locally.

Files named *.ueec.bin contain experimental relocated
machine code, not finalized UEEC container files.

## Verification Record

All compilation and empirical verification were
performed on the owner's local computer.

| Verification | Result |
|---|---|
| Previous-stage SHA-256 comparison | PASS (22/22) |
| Reference ELF generation | PASS (8/8) |
| Relocation application | PASS (13/13) |
| Boundary and overflow tests | PASS (31/31) |
| Stage 05 rebuild SHA-256 comparison | PASS (24/24) |
| GNU ld regression comparison | PASS (8/8) |
| Previous-stage tracked file modifications | None |
| Automatic ELF parsing | NOT IMPLEMENTED |
| Automatic symbol resolution | NOT IMPLEMENTED |
| Relocated payload execution | NOT RUN |

The demonstration and test executables were run
locally. The reference ELF files and relocated
machine-code payloads were not executed.

## Implications for UEEC

Potential format and implementation requirements:

- Architecture-specific relocation identifiers.
- Explicit relocation field width.
- Signed relocation addends.
- Independent source and target section identities.
- Symbol resolution before relocation application.
- Section-relative offsets.
- Explicit byte order.
- Bounds and overflow validation.
- Separation of relocation from runtime loading.

These requirements do not finalize the UEEC format.

## Conclusion

The experiment demonstrates that a minimal
relocation engine can reproduce GNU ld machine-code
outputs for the supported x86-64 relocation types.

The validated engine provides a foundation for
future object parsing, symbol resolution,
multi-object linking and executable container loading.

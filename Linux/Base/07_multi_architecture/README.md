# Stage 07 — Multi-Architecture ELF and ABI Analysis

## Objective

Investigate architecture-dependent machine code,
ELF structures, application binary interfaces,
data layouts, byte ordering, relocation records
and Linux system call conventions.

Identify experimentally supported requirements
for a future architecture-independent UEEC
container and architecture-specific processing
components.

## Environment

- Date: 2026-12-23
- Operating system: Ubuntu 26.04.1 LTS
- Host architecture: x86-64
- Host processor: Intel Core i5-10400
- GCC: 15.2.0
- GNU Binutils linker: 2.46
- Optimization: -O2
- Compilation model: freestanding

All compilation and empirical verification were
performed exclusively on the owner's local computer.

No cloud compilation, emulation or target execution
was performed.

## Target Configurations

| Target | ELF Class | Machine | Data model | Byte order |
|---|---|---|---|---|
| x86-64 | ELF64 | x86-64 | LP64 | LE |
| i386 | ELF32 | i386 | ILP32 | LE |
| x32 | ELF32 | x86-64 | ILP32 | LE |
| AArch64 | ELF64 | AArch64 | LP64 | LE |
| AArch64 BE | ELF64 | AArch64 | LP64 | BE |
| ARMv7 | ELF32 | ARM | ILP32 | LE |
| RV64 | ELF64 | RISC-V | LP64 | LE |
| RV32 | ELF32 | RISC-V | ILP32 | LE |

RISC-V configurations use RV64IMAC and RV32IMAC
with LP64 and ILP32 soft-float ABIs respectively.

ARMv7 uses ARM instruction mode, ARMv7-A and
the hard-float ABI with VFPv3-D16.

The eight configurations do not represent eight
independent instruction set architectures.

## Experimental Sources

- add.c
- abi_probe.c
- storage_probe.c
- reloc_probe.c
- syscall_probe.c

The addition and ABI probes cover seven target
configurations.

The storage, relocation and syscall probes cover
all eight target configurations.

## Addition Function

The same C addition function was compiled for
seven target configurations.

| Target | ELF size | CODE size | CODE alignment |
|---|---:|---:|---:|
| x86-64 | 840 | 4 | 16 |
| i386 | 588 | 9 | 16 |
| x32 | 584 | 4 | 16 |
| AArch64 | 992 | 8 | 32 |
| ARMv7 | 812 | 8 | 4 |
| RV64 | 1232 | 4 | 2 |
| RV32 | 896 | 4 | 2 |

All sizes and alignments are in bytes.

No relocation records were present.

Machine-code bytes:

| Target | Hexadecimal bytes |
|---|---|
| x86-64 | 8D 04 37 C3 |
| i386 | 8B 44 24 08 03 44 24 04 C3 |
| x32 | 8D 04 37 C3 |
| AArch64 | 00 00 01 0B C0 03 5F D6 |
| ARMv7 | 01 00 80 E0 1E FF 2F E1 |
| RV64 | 2D 9D 82 80 |
| RV32 | 2E 95 82 80 |

The x86-64 and x32 addition payloads are identical.

Identical machine-code bytes do not establish
general ABI compatibility.

Code size alone does not establish performance.

## ELF Structural Differences

| Property | ELF32 | ELF64 |
|---|---:|---:|
| ELF header | 52 | 64 |
| Section header | 40 | 64 |
| Symbol table entry | 16 | 24 |
| REL entry observed | 8 | Not examined |
| RELA entry observed | 12 | 24 |

ELF class and machine identity are independent
properties.

The x32 objects use ELF32 with the x86-64
machine identifier.

## ABI Layout

Values are expressed as size/alignment in bytes.

| Type | x86-64 | i386 | x32 | AArch64 | ARMv7 | RV64 | RV32 |
|---|---|---|---|---|---|---|---|
| char | 1/1 | 1/1 | 1/1 | 1/1 | 1/1 | 1/1 | 1/1 |
| short | 2/2 | 2/2 | 2/2 | 2/2 | 2/2 | 2/2 | 2/2 |
| int | 4/4 | 4/4 | 4/4 | 4/4 | 4/4 | 4/4 | 4/4 |
| long | 8/8 | 4/4 | 4/4 | 8/8 | 4/4 | 8/8 | 4/4 |
| long long | 8/8 | 8/4 | 8/8 | 8/8 | 8/8 | 8/8 | 8/8 |
| pointer | 8/8 | 4/4 | 4/4 | 8/8 | 4/4 | 8/8 | 4/4 |
| float | 4/4 | 4/4 | 4/4 | 4/4 | 4/4 | 4/4 | 4/4 |
| double | 8/8 | 8/4 | 8/8 | 8/8 | 8/8 | 8/8 | 8/8 |
| long double | 16/16 | 12/4 | 16/16 | 16/16 | 8/8 | 16/16 | 16/16 |

Equal size and alignment do not establish
identical data representation or calling conventions.

The ABI probe records are stored in the custom
.probe.abi section.

## Storage Layout

| Target | ELF size | Struct size | Struct alignment | DATA alignment | BSS alignment |
|---|---:|---:|---:|---:|---:|
| x86-64 | 1160 | 32 | 8 | 32 | 32 |
| i386 | 824 | 24 | 4 | 4 | 32 |
| x32 | 824 | 24 | 8 | 16 | 32 |
| AArch64 | 1432 | 32 | 8 | 8 | 16 |
| AArch64 BE | 1432 | 32 | 8 | 8 | 16 |
| ARMv7 | 1132 | 24 | 8 | 8 | 4 |
| RV64 | 1520 | 32 | 8 | 8 | 8 |
| RV32 | 1092 | 24 | 8 | 8 | 4 |

Structure field offsets:

| Field | LP64 | ILP32 |
|---|---:|---:|
| tag | 0 | 0 |
| word32 | 4 | 4 |
| word | 8 | 8 |
| pointer | 16 | 12 |
| word64 | 24 | 16 |

The investigated BSS objects require 4096 bytes
of zero-initialized memory in every configuration.

The BSS file payload size is zero.

All read-only message payloads contain:

    55 45 45 43 00

RISC-V uses .srodata for the read-only message.

Section alignment and C type alignment must be
distinguished.

## Endianness

The AArch64 Little Endian and Big Endian storage
objects have identical structure layouts.

The initialized multi-byte integer fields are
stored in opposite byte orders.

The extracted relocation-probe and syscall-probe
machine-code payloads are byte-identical between
the two AArch64 endian configurations.

Consequently, container metadata byte order,
target data byte order and instruction encoding
must be treated as independent design concerns.

This experiment does not validate arbitrary
endianness conversion of executable payloads.

## Relocation Analysis

The relocation probe contains:

- A call to an undefined external function.
- Access to an undefined external data symbol.
- A pointer initialized to an external symbol.

| Target | ELF size | CODE size | Relocation form | Entries |
|---|---:|---:|---|---:|
| x86-64 | 1256 | 39 | RELA | 3 |
| i386 | 872 | 38 | REL | 3 |
| x32 | 868 | 23 | RELA | 3 |
| AArch64 | 1464 | 44 | RELA | 4 |
| AArch64 BE | 1464 | 44 | RELA | 4 |
| ARMv7 | 1116 | 32 | REL | 4 |
| RV64 | 1832 | 30 | RELA | 7 |
| RV32 | 1300 | 30 | RELA | 7 |

A total of 35 relocation records were observed.

Six records are R_RISCV_RELAX markers.

### x86-64

- R_X86_64_PLT32
- R_X86_64_PC32
- R_X86_64_64

### x32

- R_X86_64_PLT32
- R_X86_64_PC32
- R_X86_64_32

### i386

- R_386_PC32
- R_386_32

### AArch64

- R_AARCH64_CALL26
- R_AARCH64_ADR_PREL_PG_HI21
- R_AARCH64_LDST32_ABS_LO12_NC
- R_AARCH64_ABS64

### ARMv7

- R_ARM_CALL
- R_ARM_MOVW_ABS_NC
- R_ARM_MOVT_ABS
- R_ARM_ABS32

### RISC-V

- R_RISCV_CALL_PLT
- R_RISCV_HI20
- R_RISCV_LO12_I
- R_RISCV_RELAX
- R_RISCV_32
- R_RISCV_64

Relocation processing may require changes to
instruction bit fields, multiple instructions,
related relocation records and linker relaxation.

Pointer relocation widths differ between
32-bit and 64-bit data models.

RISC-V pointer payloads are stored in .sdata
in this experiment.

The new relocation types were inspected only.
Their application was not implemented or tested.

The Stage 05 relocation engine remains unchanged.

## Linux System Call Analysis

The syscall probe implements an experimental
non-returning exit(0) entry function.

| Target | ELF size | CODE size | Syscall number | Instruction |
|---|---:|---:|---|---|
| x86-64 | 856 | 9 | 60 | syscall |
| i386 | 608 | 10 | 1 | int 0x80 |
| x32 | 604 | 9 | 0x4000003C | syscall |
| AArch64 | 1008 | 12 | 93 | svc |
| AArch64 BE | 1008 | 12 | 93 | svc |
| ARMv7 | 832 | 16 | 1 | svc |
| RV64 | 1248 | 10 | 93 | ecall |
| RV32 | 912 | 10 | 93 | ecall |

No relocation records were present in these objects.

The RV32 and RV64 syscall machine-code payloads
are byte-identical.

The AArch64 LE and BE syscall machine-code
payloads are byte-identical.

The x86-64 and x32 syscall payloads differ at
byte offset 4 only.

The compiler-generated i386 and ARMv7 payloads
include stack write instructions.

These observations do not establish runtime
compatibility or kernel support.

No syscall payload was executed.

## Reference Artifacts

| Group | ELF objects | Raw binaries |
|---|---:|---:|
| Addition | 7 | 7 |
| ABI | 7 | 7 |
| Storage | 8 | 24 |
| Relocation | 8 | 16 |
| System call | 8 | 8 |
| Total | 38 | 62 |

The SHA256SUMS manifest contains 100 entries.

No separate BSS memory payload is stored.

## Reproducible Build

Build and verification components:

- Makefile
- build_artifacts.sh
- check_artifacts.py
- SHA256SUMS

Run on the owner's local computer:

    make -B -n check
    make -B check

The reproducible build uses an isolated temporary
directory.

The original experimental artifacts and previous
stages remain unchanged.

The original SHA-256 manifest is used for
comparison and is not regenerated by the build.

The build does not install dependencies,
perform emulation or execute target payloads.

Bit-identical reproduction is verified for
the recorded local toolchain configuration.
Other toolchain versions have not been verified.

## Verification Record

| Verification | Passed | Total |
|---|---:|---:|
| Previous-stage SHA-256 checks | 57 | 57 |
| Original artifact SHA-256 checks | 100 | 100 |
| Original artifact validation | 16 | 16 |
| Rebuilt artifact SHA-256 checks | 100 | 100 |
| Rebuilt artifact validation | 16 | 16 |
| Total | 289 | 289 |

The artifact validation script performs two
artifact-count checks and fourteen binary
comparisons.

The total represents check invocations, not
289 independent experimental properties.

Additional verification:

- Target compilation: PASS (8/8 configurations)
- Shell syntax inspection: PASS
- Makefile dry run: PASS
- Previous-stage tracked modifications: None
- Target program execution: NOT RUN
- New relocation application: NOT RUN
- Automatic ELF parsing: NOT IMPLEMENTED
- Cross-platform runtime loading: NOT IMPLEMENTED

## Implications for UEEC

The experiments identify the following candidate
format and implementation requirements:

- Independent ISA and ABI identifiers.
- Architecture extension metadata.
- Independent data model identification.
- Pointer and address width representation.
- Operating system and execution environment identity.
- Container metadata byte order.
- Target data byte order.
- Target instruction encoding rules.
- Independent section alignment.
- Stored payload and required memory sizes.
- Explicit memory initialization policies.
- Section permissions and identities.
- Symbol definitions, references and binding.
- Architecture-specific relocation identifiers.
- Explicit and implicit addend handling.
- Relocation field widths and bit-field processing.
- Related relocation records and relaxation policy.
- Multiple object module support.
- Separation of conversion, linking and loading.

These are research-derived candidate requirements.

No final UEEC binary format or architecture
identifier registry is defined by this stage.

## Conclusion

The experiment demonstrates that ELF class,
machine identity, ABI, data layout, endianness
and operating system calling conventions cannot
be inferred solely from machine-code bytes.

The eight target configurations provide a
reproducible research foundation for designing
an architecture-independent container with
architecture-specific processing components.

All 100 reference artifacts were reproduced
byte-for-byte using the recorded local toolchains.

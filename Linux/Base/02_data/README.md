# Stage 02 — Initialized Data and Relocation Analysis

## Objective

Analyze initialized writable data in GCC-generated ELF relocatable object files.

Investigate data modification, absolute addressing, PC-relative addressing and multiple relocations targeting the same data section.

## Environment

- Date: 2026-12-23
- Operating system: Ubuntu 26.04.1 LTS
- Architecture: x86-64
- Byte order: Little endian
- Compiler: GCC 15.2.0
- Object format: ELF64
- Object type: ET_REL
- Runtime interface: Linux system calls

## Source

The program defines an initialized writable character array containing "Hello\n".

It modifies the first character from H to J, requests the Linux write system call to output six bytes and then invokes the exit system call.

The expected runtime output is "Jello" followed by a newline.

Runtime execution has not been performed.

## Build

```sh
make all
```

Perform static inspection:

```sh
make hex
make disasm
make info
make analysis
```

## Experimental Results

| Property | Non-PIE | PIE |
|---|---:|---:|
| ELF object size | 1064 bytes | 1064 bytes |
| ELF header size | 64 bytes | 64 bytes |
| Section headers | 10 | 10 |
| Symbol table entries | 5 | 5 |
| .text size | 36 bytes | 38 bytes |
| .text alignment | 16 | 16 |
| .data size | 7 bytes | 7 bytes |
| .data alignment | 1 | 1 |
| .bss size | 0 bytes | 0 bytes |
| Relocation entries | 2 | 2 |
| Relocation entry size | 24 bytes | 24 bytes |
| Relocation table size | 48 bytes | 48 bytes |

## Machine Code

### Non-PIE

```text
B8 01 00 00 00 BE 00 00 00 00 BA 06
00 00 00 C6 05 00 00 00 00 4A 48 89
C7 0F 05 B8 3C 00 00 00 31 FF 0F 05
```

### PIE

```text
B8 01 00 00 00 C6 05 00 00 00 00 4A
BA 06 00 00 00 48 8D 35 00 00 00 00
48 89 C7 0F 05 B8 3C 00 00 00 31 FF
0F 05
```

## Initialized Data

Both object files contain identical initial data:

```text
48 65 6C 6C 6F 0A 00
```

The expected data after successful execution of the store instruction is:

```text
4A 65 6C 6C 6F 0A 00
```

The second representation is an expected runtime state, not an observed runtime result.

The write system call requests six bytes, excluding the terminating null byte.

## Section Attributes

| Section | ELF type | Flags |
|---|---|---|
| .text | PROGBITS | AX |
| .data | PROGBITS | WA |
| .bss | NOBITS | WA |
| .rela.text | RELA | I |

Actual runtime memory permissions must be established by the loader
or execution environment.

## Relocation Analysis

All four relocation entries target the .data section through symbol index 2.

| Property | Non-PIE #1 | Non-PIE #2 | PIE #1 | PIE #2 |
|---|---|---|---|---|
| Type | R_X86_64_32 | R_X86_64_PC32 | R_X86_64_PC32 | R_X86_64_PC32 |
| Type ID | 10 | 2 | 2 | 2 |
| Offset | 0x06 | 0x11 | 0x07 | 0x14 |
| Addend | 0 | -5 | -5 | -4 |
| Width | 32 bits | 32 bits | 32 bits | 32 bits |
| Symbol index | 2 | 2 | 2 | 2 |
| Target | .data | .data | .data | .data |

Relocation formulas:

- R_X86_64_32: S + A
- R_X86_64_PC32: S + A - P

Where:

- S: Resolved symbol address.
- A: Explicit relocation addend.
- P: Address of the relocation field.

The PC-relative store instruction uses an addend of -5 because
the displacement field is followed by an additional immediate byte.

The PC-relative LEA instruction uses an addend of -4.

The non-PIE object contains both absolute and PC-relative relocations.
The PIE object contains two PC-relative relocations.

## Cross-Stage Data Comparison

The initialized data from Stage 02 is byte-identical to the read-only
data from Stage 01.

SHA-256:

```text
4489da8560f1972a4c83bdf0c8d6be3f41896dc4f7fa41cb65a6a52ae08c3289
```

Despite identical initial content, the sections have different
mutability requirements.

Shared initial content must not imply shared writable runtime state
between independent execution contexts.

## Implications for UEEC

Potential format requirements include:

- Initialized writable data.
- Independent section content and attributes.
- Multiple relocations within a code section.
- Multiple relocations targeting a single data section.
- Absolute and PC-relative relocation types.
- Explicit signed relocation addends.
- Architecture-specific relocation semantics.
- Independent writable runtime instances.

These requirements do not constitute a finalized UEEC binary format
specification.

## Reference Artifacts

- `data.c`
- `data.o`
- `data.pie.o`
- `data.text.bin`
- `data.pie.text.bin`
- `data.data.bin`
- `data.pie.data.bin`
- `Makefile`
- `SHA256SUMS`

## Reproducibility

```sh
make -B all
make check
```

Cross-stage comparison:

```sh
cmp ../01_write/write.rodata.bin data.data.bin
```

## Verification Record

Date: 2026-12-23

All compilation and empirical verification were performed exclusively
on the owner's local computer.

| Verification | Result |
|---|---|
| Non-PIE compilation | PASS |
| PIE compilation | PASS |
| ELF structural inspection | PASS |
| Machine-code extraction | PASS |
| Initialized data extraction | PASS |
| Rebuild SHA-256 comparison | PASS (6/6) |
| Non-PIE / PIE data comparison | PASS |
| Stage 01 / Stage 02 data comparison | PASS |
| Relocation application | NOT RUN |
| Runtime execution | NOT RUN |

## Conclusion

The experiment demonstrates how GCC represents initialized writable
data and multiple relocations in ELF object files.

Identical initial binary content can have different section attributes
and runtime mutability requirements.

These observations provide a further experimental foundation for
the development of UEEC v3.0.

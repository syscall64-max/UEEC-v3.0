# Stage 01 — Write System Call and Relocation Analysis

## Objective

Analyze GCC-generated ELF relocatable object files containing executable code, read-only data and relocation metadata.

Compare absolute and PC-relative addressing using the same C source with non-PIE and PIE compilation modes.

## Environment

- Operating system: Ubuntu 26.04.1 LTS
- Architecture: x86-64
- Byte order: Little endian
- Compiler: GCC 15.2.0
- Object format: ELF64
- Object type: ET_REL
- Runtime interface: Linux system calls

## Source

The program invokes the Linux write system call to write six bytes to standard output, followed by the exit system call.

No standard C library is required by the source.

## Build

```sh
make all
```

Inspect the generated objects:

```sh
make hex
make disasm
make info
```

Perform complete static inspection:

```sh
make analysis
```

## Experimental Results

| Property | Non-PIE | PIE |
|---|---:|---:|
| ELF object size | 1104 bytes | 1104 bytes |
| ELF header size | 64 bytes | 64 bytes |
| Section headers | 11 | 11 |
| Symbol table entries | 5 | 5 |
| .text size | 29 bytes | 31 bytes |
| .text alignment | 16 | 16 |
| .rodata size | 7 bytes | 7 bytes |
| .rodata alignment | 1 | 1 |
| .data size | 0 bytes | 0 bytes |
| .bss size | 0 bytes | 0 bytes |
| Relocation entries | 1 | 1 |
| Relocation entry size | 24 bytes | 24 bytes |

## Machine Code

### Non-PIE

```text
B8 01 00 00 00 BE 00 00 00 00
BA 06 00 00 00 48 89 C7 0F 05
B8 3C 00 00 00 31 FF 0F 05
```

### PIE

```text
B8 01 00 00 00 48 8D 35 00 00 00 00
BA 06 00 00 00 48 89 C7 0F 05
B8 3C 00 00 00 31 FF 0F 05
```

## Read-Only Data

Both object files contain identical read-only data.

```text
48 65 6C 6C 6F 0A 00
```

The section contains seven bytes. The write system call requests six bytes, excluding the terminating null byte.

## Relocation Analysis

| Property | Non-PIE | PIE |
|---|---|---|
| Relocation section | .rela.text | .rela.text |
| Target section | .rodata | .rodata |
| Symbol index | 3 | 3 |
| Relocation type | R_X86_64_32 | R_X86_64_PC32 |
| Type identifier | 10 | 2 |
| Patch offset | 0x06 | 0x08 |
| Patch width | 32 bits | 32 bits |
| Addend | 0 | -4 |
| Formula | S + A | S + A - P |

Where:

- S: Resolved symbol address.
- A: Explicit relocation addend.
- P: Address of the relocation field.

The non-PIE variant uses a 32-bit absolute address with an unsigned representability requirement.

The PIE variant uses a signed 32-bit PC-relative displacement.

Neither extracted machine-code section is independently executable as supplied. The required relocation must first be resolved.

## Implications for UEEC

This experiment identifies potential requirements for:

- Independent code and data sections.
- Shared read-only data.
- Architecture-specific relocation types.
- Signed relocation addends.
- Section alignment and memory permissions.
- Entry-point identification.

These requirements do not constitute a finalized UEEC binary format specification.

## Reference Artifacts

- `write.c`
- `write.o`
- `write.pie.o`
- `write.text.bin`
- `write.pie.text.bin`
- `write.rodata.bin`
- `write.pie.rodata.bin`
- `Makefile`
- `SHA256SUMS`

## Reproducibility

```sh
make -B all
make check
```

## Verification Record

Date: 2026-12-22

All compilation and verification were performed on the owner's local computer.

| Verification | Result |
|---|---|
| Non-PIE compilation | PASS |
| PIE compilation | PASS |
| ELF structural inspection | PASS |
| Machine-code extraction | PASS |
| Read-only data extraction | PASS |
| Read-only data byte comparison | PASS |
| Rebuild SHA-256 comparison (6/6) | PASS |
| Relocation application | NOT RUN |
| Runtime execution | NOT RUN |

## Conclusion

The same source produces different machine-code addressing and relocation representations while preserving identical read-only data.

This establishes an experimental basis for investigating independent sections, shared data and relocation representation in UEEC v3.0.

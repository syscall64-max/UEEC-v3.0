# Stage 03 — Uninitialized Data and BSS Analysis

## Objective

Analyze zero-initialized storage represented by an ELF SHT_NOBITS
section and distinguish file payload size from memory size.

## Environment

- Date: 2026-12-23
- Operating system: Ubuntu 26.04.1 LTS
- Architecture: x86-64
- Byte order: Little endian
- Compiler: GCC 15.2.0
- Object format: ELF64
- Object type: ET_REL

## Source

The program defines a 4096-byte static character array, modifies
its first byte to ASCII B and requests the Linux write system call
to output the first two bytes before invoking exit.

Expected output bytes:

```text
42 00
```

Runtime execution has not been performed.

## Experimental Results

| Property | Non-PIE | PIE |
|---|---:|---:|
| ELF object size | 1056 | 1056 |
| ELF header size | 64 | 64 |
| Section headers | 10 | 10 |
| Symbol table entries | 5 | 5 |
| .text size | 36 | 38 |
| .text alignment | 16 | 16 |
| .data size | 0 | 0 |
| .bss file payload size | 0 | 0 |
| .bss memory size | 4096 | 4096 |
| .bss alignment | 32 | 32 |
| Relocation entries | 2 | 2 |
| Relocation table size | 48 | 48 |

All sizes and alignments are expressed in bytes.

## Machine Code

Non-PIE:

```text
B8 01 00 00 00 BE 00 00 00 00 BA 02
00 00 00 C6 05 00 00 00 00 42 48 89
C7 0F 05 B8 3C 00 00 00 31 FF 0F 05
```

PIE:

```text
B8 01 00 00 00 C6 05 00 00 00 00 42
BA 02 00 00 00 48 8D 35 00 00 00 00
48 89 C7 0F 05 B8 3C 00 00 00 31 FF
0F 05
```

## BSS Section

- Section index: 4
- Section type: SHT_NOBITS
- Section flags: WA
- Section offset: 0x68
- Section size: 0x1000
- Section alignment: 32
- Stored payload: 0 bytes
- Required memory: 4096 bytes
- Initialization: zero-filled memory

The .bss and .comment sections have the same file offset.
This is valid because SHT_NOBITS occupies no file payload.

The alignment requirement applies to memory placement.

## Relocation Analysis

| Property | Non-PIE #1 | Non-PIE #2 | PIE #1 | PIE #2 |
|---|---|---|---|---|
| Type | R_X86_64_32 | R_X86_64_PC32 | R_X86_64_PC32 | R_X86_64_PC32 |
| Type ID | 10 | 2 | 2 | 2 |
| Offset | 0x06 | 0x11 | 0x07 | 0x14 |
| Addend | 0 | -5 | -5 | -4 |
| Symbol index | 2 | 2 | 2 | 2 |
| Target | .bss | .bss | .bss | .bss |
| Width | 32 bits | 32 bits | 32 bits | 32 bits |

Relocation formulas:

- R_X86_64_32: S + A
- R_X86_64_PC32: S + A - P

## Cross-Stage Comparison

The corresponding relocation records from Stage 02 and Stage 03
are byte-identical for both compilation modes.

However, symbol index 2 refers to .data in Stage 02 and .bss
in Stage 03.

Identical relocation records do not necessarily imply identical
relocation semantics without the corresponding symbol and section
metadata.

## Implications for UEEC

Potential format requirements include:

- Independent file payload and memory sizes.
- Sections without stored payload.
- Zero-initialized memory allocation.
- Independent section alignment.
- Section type and memory permissions.
- Relocations targeting zero-initialized storage.
- Explicit target resolution.
- Independent writable runtime instances.

These requirements do not finalize the UEEC binary format.

## Reference Artifacts

- bss.c
- bss.o
- bss.pie.o
- bss.text.bin
- bss.pie.text.bin
- Makefile
- SHA256SUMS

No separate BSS binary payload is stored.

## Reproducibility

```sh
make -B all
make check
make analysis
```

Cross-stage relocation comparison in Bash:

```sh
cmp <(readelf -x .rela.text ../02_data/data.o) \
    <(readelf -x .rela.text bss.o)

cmp <(readelf -x .rela.text ../02_data/data.pie.o) \
    <(readelf -x .rela.text bss.pie.o)
```

## Verification Record

All compilation and empirical verification were performed
exclusively on the owner's local computer.

| Verification | Result |
|---|---|
| Non-PIE compilation | PASS |
| PIE compilation | PASS |
| ELF structural inspection | PASS |
| Machine-code extraction | PASS |
| Rebuild SHA-256 comparison | PASS (4/4) |
| Non-PIE cross-stage relocation comparison | PASS |
| PIE cross-stage relocation comparison | PASS |
| Relocation application | NOT RUN |
| Runtime execution | NOT RUN |

## Conclusion

ELF can describe memory regions without storing their initial
contents in the object file.

The experiment demonstrates the importance of separating stored
content, memory requirements, initialization policies and
relocation target metadata in UEEC v3.0.

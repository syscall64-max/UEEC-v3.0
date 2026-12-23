# Stage 04 — Functions and Symbol Tables

## Objective

Investigate function organization, symbol binding, function calls
and relocations in GCC-generated ELF object files.

Compare monolithic code with independently organized function
sections using the -ffunction-sections compiler option.

## Environment

- Date: 2026-12-23
- Operating system: Ubuntu 26.04.1 LTS
- Architecture: x86-64
- Byte order: Little endian
- Compiler: GCC 15.2.0
- Object format: ELF64
- Object type: ET_REL

## Source

The experiment defines three functions:

- local_add: local function.
- global_double: global function.
- experiment_entry: global entry function for the experiment.

The expected return value is 42.

The noipa attribute is used to prevent interprocedural
optimization from eliminating the function calls.

The experiment does not define an operating-system entry point.
Runtime execution has not been performed.

## Experimental Results

| Property | Monolithic | Modular |
|---|---:|---:|
| ELF object size | 1096 B | 1376 B |
| CODE payload | 68 B | 46 B |
| Non-empty CODE sections | 1 | 3 |
| Internal CODE padding | 22 B | 0 B |
| Section headers | 10 | 13 |
| Symbol table entries | 5 | 6 |
| Function symbols | 3 | 3 |
| Relocation entries | 1 | 2 |
| Relocation table size | 24 B | 48 B |

The modular variant reduces stored CODE payload by 22 bytes,
approximately 32.35 percent.

The ELF object size increases by 280 bytes, approximately
25.55 percent.

These measurements do not establish the final runtime memory
footprint or performance.

## Monolithic Code Organization

| Function | Symbol index | Offset | Size | Binding |
|---|---:|---:|---:|---|
| local_add | 2 | 0x00 | 5 B | LOCAL |
| global_double | 3 | 0x10 | 5 B | GLOBAL |
| experiment_entry | 4 | 0x20 | 36 B | GLOBAL |

All three functions belong to section index 1, .text.

The code contains 22 bytes of internal NOP padding.

## Modular Code Organization

| Function | Symbol index | Section index | Offset | Size |
|---|---:|---:|---:|---:|
| local_add | 3 | 4 | 0 | 5 B |
| global_double | 4 | 5 | 0 | 5 B |
| experiment_entry | 5 | 6 | 0 | 36 B |

Each function has a separate executable section with
an alignment requirement of 16 bytes.

Runtime placement may still require alignment padding.

## Machine Code

local_add:

```text
48 8D 04 37 C3
```

global_double:

```text
48 8D 04 3F C3
```

Modular experiment_entry:

```text
48 83 EC 08 BE 0A 00 00 00 BF 0A 00
00 00 E8 00 00 00 00 48 89 C7 E8 00
00 00 00 48 83 C4 08 48 83 C0 02 C3
```

## Relocation Analysis

| Property | Monolithic | Modular #1 | Modular #2 |
|---|---|---|---|
| Type | R_X86_64_PLT32 | R_X86_64_PC32 | R_X86_64_PLT32 |
| Type ID | 4 | 2 | 4 |
| Offset | 0x37 | 0x0F | 0x17 |
| Symbol index | 3 | 2 | 4 |
| Symbol type | FUNC | SECTION | FUNC |
| Target | global_double | .text.local_add | global_double |
| Addend | -4 | -4 | -4 |
| Patch width | 32 bits | 32 bits | 32 bits |

The monolithic local function call is already resolved within
the code section.

Its encoded displacement is -51:

```text
E8 CD FF FF FF
```

In the modular variant, the same call requires relocation:

```text
E8 00 00 00 00
```

Independently moving functions requires preserving or updating
all affected references.

A PLT32 relocation does not necessarily require a PLT in the
final executable.

## Function Binary Comparison

The local_add and global_double machine-code bytes are identical
between the two compilation modes.

The experiment_entry functions differ only at the four-byte
displacement field of the first CALL instruction.

| Function-relative offset | Monolithic | Modular |
|---|---|---|
| 0x0F | CD | 00 |
| 0x10 | FF | 00 |
| 0x11 | FF | 00 |
| 0x12 | FF | 00 |

All remaining 32 bytes are identical.

## Implications for UEEC

Potential format requirements include:

- Multiple functions within a single CODE section.
- Independent function sections.
- Function offsets and sizes.
- Local and global symbol binding.
- Section and function symbol references.
- Architecture-specific function call relocations.
- Independent section alignment.
- Preservation of resolved internal references.

Monolithic, modular and hybrid CODE organization remain
candidate designs rather than finalized format structures.

## Reference Artifacts

- functions.c
- functions.o
- functions.sections.o
- functions.text.bin
- local_add.bin
- global_double.bin
- experiment_entry.bin
- Makefile
- SHA256SUMS

## Reproducibility

```sh
make -B all
make check
make analysis
```

Entry function comparison:

```sh
python3 - <<'PY'
from pathlib import Path

a = Path("functions.text.bin").read_bytes()[0x20:0x44]
b = Path("experiment_entry.bin").read_bytes()

assert len(a) == len(b) == 36
assert [i for i, (x, y) in enumerate(zip(a, b)) if x != y] == [15, 16, 17, 18]
assert a[15:19] == bytes.fromhex("cd ff ff ff")
assert b[15:19] == bytes.fromhex("00 00 00 00")

print("Entry function comparison: PASS")
PY
```

## Verification Record

All compilation and empirical verification were performed
exclusively on the owner's local computer.

| Verification | Result |
|---|---|
| Monolithic compilation | PASS |
| Modular compilation | PASS |
| ELF structural inspection | PASS |
| Binary section extraction | PASS |
| Rebuild SHA-256 comparison | PASS (6/6) |
| Local function comparison | PASS |
| Global function comparison | PASS |
| Entry function comparison | PASS |
| Relocation application | NOT RUN |
| Runtime execution | NOT RUN |

## Conclusion

Function code can be organized as a single code section or
multiple independent sections.

The selected organization affects padding, symbol metadata
and relocation requirements.

The experiment provides a basis for investigating flexible
CODE organization in UEEC v3.0.

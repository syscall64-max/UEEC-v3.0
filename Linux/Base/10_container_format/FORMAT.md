# Stage 10 — UEEC Container Format

## Design Checkpoint

- Project generation: UEEC v3.0
- Date: 2026-12-27
- Baseline: bf51cbb
- Status: Owner-approved structural decisions;
  complete wire specification pending.
- Implementation: NOT STARTED
- Compilation and testing: NOT RUN

## Historical References

The following historical design records remain unchanged:

- UEEC commit 4f39c30:
  Proposed 64-bit Node Header.
- UEEC commit 90f74fb:
  UEEC 3.0 initial design, Package Header and Package Layout.

This checkpoint supersedes the corresponding header
layout decisions for the UEEC-v3.0 repository only.

## File Header

The File Header is 80 bits (10 bytes).

```c
typedef struct UEEC_PACKED {
    uint8_t magic[4];

    uint8_t version : 7,
            endian  : 1;

    uint8_t format;
    uint16_t packages;
    uint16_t names;

} ueec_hdr, *pueec_hdr;
```

| Field | Width | File offset |
|---|---:|---:|
| magic | 32 bits | 0 |
| version | 7 bits | 4 |
| endian | 1 bit | 4 |
| format | 8 bits | 5 |
| packages | 16 bits | 6 |
| names | 16 bits | 8 |
| Total | 80 bits | |

The version occupies bits 0–6 of byte 4.
The endian indicator occupies bit 7.

The exact four-byte magic value and the new wire
version remain open decisions.

## Format Field

The format field is a file-wide property.

All packages use the same Section Header format.
The format field is no longer stored in each
Package Header.

The encoded integer width is defined mathematically:

    bits = 2^(format + 4)
    bytes = 2^(format + 1)

| Format | Integer width | Integer bytes |
|---:|---:|---:|
| 0 | 16 bits | 2 |
| 1 | 32 bits | 4 |
| 2 | 64 bits | 8 |
| 3 | 128 bits | 16 |
| 4 | 256 bits | 32 |
| 5 | 512 bits | 64 |
| 6 | 1024 bits | 128 |
| 255 | 2^259 bits | 2^256 |

The upper values describe theoretical encoding
capacity, not implemented format support.

Implementations must reject unsupported format values
before performing width calculations, allocations,
shifts or file-offset arithmetic.

Section size encoding and target architecture
address width are independent properties.

## Package Header

The Package Header is 48 bits (6 bytes).

```c
typedef struct UEEC_PACKED {
    uint64_t encode        : 1,
             kernel_mode   : 1,
             user_mode     : 1,
             program       : 1,
             library       : 1,
             console       : 1,
             service       : 1,
             machine_type  : 8,
             machine       : 12,
             system_type   : 4,
             system        : 11,
             section_count : 6;

} ueec_package_hdr, *pueec_package_hdr;
```

| Field | Bits | Logical bit positions |
|---|---:|---|
| encode | 1 | 0 |
| kernel_mode | 1 | 1 |
| user_mode | 1 | 2 |
| program | 1 | 3 |
| library | 1 | 4 |
| console | 1 | 5 |
| service | 1 | 6 |
| machine_type | 8 | 7–14 |
| machine | 12 | 15–26 |
| system_type | 4 | 27–30 |
| system | 11 | 31–41 |
| section_count | 6 | 42–47 |
| Total | 48 | 0–47 |

There are no reserved or unallocated bits.

The previous 16-bit format field has been removed.

## Package Capacity

| Property | Encoding capacity |
|---|---:|
| Machine types | 256 |
| Machine IDs per type | 4096 |
| System types | 16 |
| System IDs per type | 2048 |
| Sections per package | 64 |

The existing section count-minus-one encoding
is preserved.

Encoding capacity does not imply that every
possible identifier has already been assigned.

## Preserved Structures

The following structures and their established
field definitions remain unchanged.

| Structure | Size |
|---|---:|
| ueec_package_info | 6 bytes |
| ueec_pl16 | 4 bytes |
| ueec_pl32 | 6 bytes |
| ueec_pl64 | 10 bytes |
| ueec_sh16 | 6 bytes |
| ueec_sh32 | 10 bytes |
| ueec_sh64 | 18 bytes |

### Package Info

```c
typedef struct UEEC_PACKED {
    uint16_t package;
    uint32_t section;

} ueec_package_info, *pueec_package_info;
```

### Package Layout

The existing Package Layout field definitions
are preserved.

```c
typedef struct UEEC_PACKED {
    uint8_t section   : 6,
            load_type : 2;

    uint8_t reserved;
    uint16_t load_address;

} ueec_pl16, *pueec_pl16;


typedef struct UEEC_PACKED {
    uint8_t section   : 6,
            load_type : 2;

    uint8_t reserved;
    uint32_t load_address;

} ueec_pl32, *pueec_pl32;


typedef struct UEEC_PACKED {
    uint8_t section   : 6,
            load_type : 2;

    uint8_t reserved;
    uint64_t load_address;

} ueec_pl64, *pueec_pl64;
```

### Section Headers

```c
typedef struct UEEC_PACKED {
    uint16_t type;
    uint16_t section_size;
    uint16_t data_size;

} ueec_sh16, *pueec_sh16;


typedef struct UEEC_PACKED {
    uint16_t type;
    uint32_t section_size;
    uint32_t data_size;

} ueec_sh32, *pueec_sh32;


typedef struct UEEC_PACKED {
    uint16_t type;
    uint64_t section_size;
    uint64_t data_size;

} ueec_sh64, *pueec_sh64;
```

## Wire Serialization

C declarations illustrate the logical field definitions.

Native C bit-field layout, structure padding and host
byte order must not determine the serialized format.

The File Header occupies exactly 10 wire bytes.

The Package Header occupies exactly 6 wire bytes,
independently of the compiler's structure layout.

Future readers and writers must use explicit
byte-order-aware serialization and validation.

## Open Design Decisions

- Exact four-byte magic signature.
- New wire version and historical format detection.
- Implementation of integer widths above 64 bits.
- Package Layout load-type semantics.
- Mapping of Stage 09 target and ABI metadata.
- Section alignment and logical zero-fill representation.
- Symbol and relocation serialization.

These questions must not be resolved by silently
changing approved field definitions.

## Development Policy

Previous research stages remain unchanged.

The original UEEC repository remains unchanged.

All compilation and testing must be performed
on the owner's local computer.

No GitHub Actions builds or tests are permitted.

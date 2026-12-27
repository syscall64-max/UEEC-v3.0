# Stage 10 — UEEC Container Format

## Design Checkpoint

- Project generation: UEEC v3.0
- Date: 2026-12-27
- Baseline: bf51cbb
- Status: Base container implementation completed;
  deferred architectural decisions remain open.
- Implementation: COMPLETED within documented scope
- Local compilation and testing: PASS
- Sanitizer validation: PASS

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

## Magic Signature and Wire Version

The magic signature is UEEC.

    55 45 45 43

    #define UEEC_MAGIC_SIZE 4u
    #define UEEC_MAGIC_INIT { 0x55, 0x45, 0x45, 0x43 }

    #define UEEC_VERSION       1u
    #define UEEC_ENDIAN_LITTLE 0u
    #define UEEC_ENDIAN_BIG    1u

The magic signature has no terminating NUL byte.
It is independent of byte order.

Wire version 1 is independent of project generation.

| Byte order | Header byte 4 |
|---|---|
| Little-endian | 0x01 |
| Big-endian | 0x81 |

Historical _GM signatures must not be interpreted
as the new UEEC wire format.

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

The current implementation supports format values
0, 1 and 2.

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

### Historical Package Layout — Deferred

The historical Package Layout declarations are
retained for reference only.

They are not part of the base container wire format.

No mandatory load-address table is stored.

Specialized loading optimizations may be investigated
after the existing UEEC functionality is reproduced.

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

## File Organization

The remaining tables preserve their historical
UEEC ordering.

1. File Header.
2. Package Headers.
3. Package Info records.
4. Section Headers.
5. Name Lengths.
6. Package Name Indexes.
7. Name Data.
8. Section Data.

The mandatory Package Layout table is omitted.

### Table Dimensions

| Identifier | Meaning |
|---|---|
| P | Package count |
| M | Package Info record count |
| S | Global section count |
| N | Name count |
| W | Format-selected integer width in bytes |
| L | Total name-data size in bytes |

    W = 2^(format + 1)

W may be calculated only after validating that
the encoded format is supported.

### Table Sizes

| Table | Size in bytes |
|---|---|
| File Header | 10 |
| Package Headers | 6 * P |
| Package Info | 6 * M |
| Section Headers | (2 + 2 * W) * S |
| Name Lengths | N |
| Package Name Indexes | 2 * P |
| Name Data | L |

The total metadata size is:

    metadata_size =
        10
        + 6 * P
        + 6 * M
        + (2 + 2 * W) * S
        + N
        + 2 * P
        + L

Metadata tables are contiguous and appear
in the specified order.

### Package and Section Relationships

Each package implicitly references global section 0,
the shared HEADER section.

Explicit Package Info records must not reference
global section 0.

The stored package section_count represents
the actual section count minus one.

    M = sum(package.section_count)

Explicit mapping indexes must reference existing packages.

Global section indexes are contiguous, starting at 0.
Multiple packages may reference the same global section.

If explicit mapping records exist:

    S = 1 + maximum global section index

If no explicit mapping records exist:

    S = 1

Every nonzero global section index must be referenced.

Package-local section numbering follows the order
of its explicit Package Info records.

Local section 0 refers to the shared HEADER.

### Name Data

The name lengths are stored as unsigned bytes.

    L = sum(name_lengths)

Package name indexes are 16-bit values in
the file's byte order.

Name indexes are zero-based.

Every package name index must be smaller
than the name count.

Name lengths range from 1 to 255 bytes.

Names are length-delimited byte sequences.
A terminating NUL byte is not required.

Multiple packages may reference the same name.

### Bounds Validation

All count, size and offset calculations must
be checked for integer overflow and file bounds.

Unknown format values must be rejected before
width calculation or allocation.

The metadata size is independent of subsequent
payload placement and alignment padding.

Physical storage rules are defined below.
Alignment requirements remain under review.

## Physical Section Storage

Section Header structures remain unchanged.

### Uniform Section Size Semantics

For ordinary sections:

    data_size = meaningful logical size
    section_size = data_size + padding

Both values describe the section in its logical
memory representation.

The section type determines whether the section
has a physical payload in the file.

### HEADER

Global section 0 is the shared container HEADER.
It begins at file offset 0.

    data_size = metadata_size
    section_size = metadata_size + padding

The HEADER physical file span is section_size.

Runtime HEADER construction is a separate operation.

### File-Backed Sections

For CODE, INIT_DATA, CONSTANT_DATA, RELOCATION,
EXPORT, IMPORT, DEBUG, TLS, RESOURCE and METADATA:

    physical_file_span = section_size

The file contains the meaningful payload bytes
and any trailing padding.

TLS runtime interpretation remains deferred.

### Memory-Only Sections

The following existing section types represent
storage created in memory by the loader:

| Section type | Identifier |
|---|---:|
| UNINIT_DATA | 3 |
| STACK | 10 |
| HEAP | 11 |

For these section types:

    data_size = required logical storage size
    section_size = data_size + padding
    physical_file_span = 0

Only section metadata is stored in the file.

These sections do not advance the physical file cursor.

UNINIT_DATA is zero-initialized during loading.

STACK and HEAP sizes describe requested usable
storage capacity, not current occupied memory.

### Example

| Section | data_size | section_size | File span |
|---|---:|---:|---:|
| CODE | 37 | 64 | 64 |
| INIT_DATA | 7 | 16 | 16 |
| UNINIT_DATA | 5000 | 8192 | 0 |
| STACK | 65536 | 65536 | 0 |
| HEAP | 1048576 | 1048576 | 0 |

### Runtime Placement

Physical file offsets are independent of runtime
memory addresses.

Existing granularity mechanisms are preserved.

No additional Section Header fields are introduced.

Runtime addresses and memory allocation remain
the responsibility of the loader.

## Program Entry

For an executable package, local section 1
is the initial CODE section.

Program execution begins at the first byte
of this section.

No separate entry-point offset is required
in the base container.

The converter and linker must ensure that the
entry code begins at this position.

## Runtime HEADER

The loader constructs the runtime HEADER
and records the actual loaded section addresses.

Runtime addresses are indexed by package-local
section identifiers.

Local section 0 identifies the runtime HEADER.

Runtime addresses are not serialized inside
the base container metadata.

The exact runtime HEADER representation remains
subject to implementation-stage review.

## Wire Serialization

C declarations illustrate the logical field definitions.

Native C bit-field layout, structure padding and host
byte order must not determine the serialized format.

The File Header occupies exactly 10 wire bytes.

The Package Header occupies exactly 6 wire bytes,
independently of the compiler's structure layout.

The Package Header is serialized as a logical
48-bit unsigned value in the file's byte order.

Future readers and writers must use explicit
byte-order-aware serialization and validation.

## Reference Implementation Behavior

The current Writer emits zero-valued padding.

The current Reader accepts arbitrary padding bytes
and rejects unexpected trailing file bytes.

Unknown section type identifiers and unsupported
format values are rejected.

These checks establish structural validity only.

See README.md for experimental results and
implementation boundaries.

## Open Design Decisions

- Implementation of integer widths above 64 bits.
- Exact Runtime HEADER representation.
- Mapping of Stage 09 target and ABI metadata.
- Section alignment and runtime placement.
- Symbol and relocation serialization.

These questions must not be resolved by silently
changing approved field definitions.

## Development Scope

The immediate objective is to reproduce the
previous UEEC research achievements using
compiler-generated object modules.

The processing pipeline is:

    Source code
        -> Compiler
        -> ELF object
        -> ELF parser
        -> Intermediate Representation
        -> UEEC converter
        -> UEEC container
        -> UEEC loader

The existing ELF parser and Intermediate
Representation remain independent components.

Previously demonstrated UEEC functionality
must be reproduced before introducing
additional architectural features.

Server distribution, client capability negotiation,
specialized load images and advanced placement
optimization are deferred.

## Development Policy

Previous research stages remain unchanged.

The original UEEC repository remains unchanged.

All compilation and testing must be performed
on the owner's local computer.

No GitHub Actions builds or tests are permitted.

# Stage 09 — Intermediate Representation Design

## Status

- Design version: 0.1
- Status: Experimental proposal
- Date: 2026-12-27
- Main baseline: 39c27f0

## Objective

Introduce a normalized internal representation
between source object parsers and the future UEEC
container serialization layer.

The representation must preserve architecture-specific
information without depending on a single source
object file format.

The initial implementation focuses on ELF ET_REL
objects validated during Stage 08.

## Architecture

The processing pipeline consists of:

1. Source object parser.
2. Intermediate Representation importer.
3. Intermediate Representation validator.
4. Future UEEC serializer.
5. Future UEEC reader and runtime components.

These responsibilities must remain independent.

The IR is an in-memory data model.

Native C structure layouts do not define the future
UEEC binary container format.

## Core Entities

| Entity | Responsibility |
|---|---|
| Target | Architecture and ABI metadata |
| Module | Independent object module |
| Section | Storage and section attributes |
| Symbol | Definition or reference |
| Relocation | Deferred relocation request |
| Payload | Owned binary content or logical storage |

## Target Representation

Target metadata must distinguish:

- Instruction set architecture.
- Architecture-specific configuration.
- Source object format.
- Source object class.
- Data byte order.
- Instruction encoding requirements.
- Operating system ABI.
- Calling convention.
- Pointer width.
- Address model.
- Architecture-specific flags.

Unknown or unestablished properties must remain
explicitly unknown.

ELF class alone does not establish pointer width,
calling convention or complete ABI compatibility.

The original ELF machine identifier, class, encoding,
OS/ABI, ABI version and flags must be preserved.

## Module Representation

Each module represents an independent input object.

A module contains:

- Target metadata.
- Source format metadata.
- Source identity.
- Section collection.
- Symbol collection.
- Relocation collection.

A module owns its imported data.

The initial implementation supports relocatable
objects rather than already linked executable images.

## Entity Identity

Sections and symbols require module-local identities.

Names must not be used as unique identifiers.

The same name may occur in multiple sections,
symbol tables or independent modules.

Source section indices must be preserved separately
from normalized IR section identifiers.

Source symbol identity must include both its symbol
table identity and its index within that table.

Relocations must reference the correct symbol identity
rather than resolving symbols by name during import.

Identifier zero is reserved as an invalid IR identifier.

An ELF symbol table entry at source index zero may
still have its own valid IR identifier.

## Section Representation

Each section contains:

- Independent section identity.
- Original source section index.
- Owned section name.
- Normalized section category.
- Source-specific section type and flags.
- Alignment requirements.
- File payload size.
- Logical storage size.
- Payload representation.

Initial import should retain source section metadata,
including inactive and non-runtime sections.

Metadata sections must not be treated as executable
or runtime-allocated storage solely because they
contain file-backed bytes.

Original section linkage and information fields
must be preserved where applicable.

Runtime placement is not performed by the importer.

## Payload Representation

The payload model distinguishes:

- NONE: No associated payload.
- FILE: Owned file-backed bytes.
- ZERO_FILL: Logical zero-initialized storage.

File-backed payloads must be copied into storage
owned by the IR module.

ZERO_FILL payloads preserve logical storage size
without allocating the full zero-filled region.

A logical storage size is independent of the
amount of memory used by the IR implementation.

Payload representation does not define final
runtime mapping or protection flags.

## String Representation

Imported names must be copied into IR-owned storage.

String length is preserved explicitly.

Empty names and unavailable names are distinct
conditions.

Source string offsets may be preserved as metadata.

The IR must not retain borrowed pointers into
the original ELF file buffer.

## Symbol Representation

Each symbol must preserve:

- Independent symbol identity.
- Source symbol table identity.
- Source symbol index.
- Owned name.
- Binding.
- Symbol type.
- Visibility.
- Symbol value.
- Symbol size.
- Associated section, where applicable.

The representation must distinguish:

- Undefined symbols.
- Section-relative definitions.
- Absolute definitions.
- Common symbols.
- Unsupported or reserved source-specific states.

For ELF common symbols, alignment information
must not be interpreted as an ordinary section offset.

Local, global and weak symbols must remain distinct.

Importing symbols does not perform symbol resolution.

## Relocation Representation

Each relocation contains:

- Independent relocation identity.
- Source relocation table identity.
- Source relocation record index.
- Target section identity.
- Referenced symbol identity.
- Target section-relative offset.
- Source relocation identifier.
- Relocation identifier namespace.
- Addend representation.
- Original source relocation information.

The relocation namespace must retain the source
format and target architecture context.

REL and RELA records must remain distinguishable.

Explicit signed addends are preserved for RELA.

Implicit addends in REL remain unresolved until
an architecture-aware component can decode them.

Relocation field widths must not be assumed to
be universally fixed.

Multiple relocation records at the same offset
must remain representable.

The original relocation order must be preserved.

Relocations are not applied during IR construction.

## Memory Ownership

A successfully imported IR module owns:

- Module metadata.
- Section metadata.
- Symbol metadata.
- Relocation metadata.
- Imported strings.
- File-backed payloads.

The original source buffer may be released after
successful import.

A module destruction operation must release all
resources owned by that module.

Failed construction must release partially
allocated resources.

Allocation limits and integer overflow checks
must be defined before implementing the importer.

## Validation

The IR validator is separate from the importer.

Validation must check:

- Entity identity consistency.
- Module-local references.
- Collection bounds.
- Payload consistency.
- Alignment representation.
- Required metadata.
- Integer overflow conditions.

Architecture-specific relocation semantics must
not be inferred solely from generic IR fields.

Structural validation does not imply runtime
compatibility or executable safety.

## Initial Scope

The first prototype will support:

- ELF ET_REL import.
- ELF32 and ELF64.
- Little-endian and big-endian source data.
- Independent modules.
- Sections and owned payloads.
- Symbol definitions and references.
- REL and RELA records.
- Structural IR validation.

Existing Stage 08 ELF parser modules will be reused
without unnecessary modification.

## Out of Scope

- Final UEEC binary serialization.
- Automatic symbol resolution.
- Automatic section placement.
- Relocation application.
- Dynamic linking.
- Executable memory mapping.
- Target payload execution.
- COFF, PE and other object format importers.
- Exact byte-for-byte reconstruction of source files.

## Implementation Roadmap

| Stage | Responsibility |
|---|---|
| 09-A | Architecture and data model design |
| 09-B | Target and module representation |
| 09-C | Section and payload representation |
| 09-D | Symbol representation |
| 09-E | Relocation representation |
| 09-F | Memory ownership and lifecycle |
| 09-G | Structural IR validation |
| 09-H | ELF-to-IR importer |
| 09-I | Multi-architecture validation |
| 09-J | Negative tests and regression |
| 09-K | Documentation and integration |

Memory ownership rules apply from the beginning
of implementation, even before Stage 09-F.

## Development Policy

All compilation and functional testing must be
performed on the owner's local computer.

Previous-stage source files and experimental
reference artifacts must be preserved.

No GitHub Actions builds or tests are permitted.

## Conclusion

The Intermediate Representation establishes
the architectural boundary between source object
formats and the future UEEC container.

The data model will evolve according to the
experimental results of Stage 09.

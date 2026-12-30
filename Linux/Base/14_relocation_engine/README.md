# Stage 14 — UEEC Relocation Engine

## Research objective

Implement and validate the initial UEEC v3.0 relocation
engine using compiler-generated object modules converted
during Stage 11.

Integrate the validated container reader, metadata
decoders and Stage 13 symbol resolver without modifying
the approved UEEC base container format.

Validation date: 2026-12-30.

## Implementation profile

- Implementation language: C17.
- Initial target: Linux x86-64 LP64.
- Relocation type: ABS64.
- Import binding: named symbols.
- Pointer width: 64 bits.
- Payload byte order: Little Endian.
- Numeric section addresses supplied by the caller.
- Runtime memory represented by caller-owned buffers.

## Functional modules

| Module | Responsibility |
|---|---|
| ueec_abs64 | Checked address arithmetic and byte encoding |
| ueec_address_map | Package-local section address management |
| ueec_local_relocation | Local relocation plan construction |
| ueec_import_relocation | Import address calculation |
| ueec_patch_plan | Combined patch normalization and conflict detection |
| ueec_patch_apply | Preflight validation and buffer modification |
| ueec_relocation_engine | Integrated relocation plan preparation |

## Integrated architecture

    Validated UEEC containers
               |
        Package views
               |
        Symbol resolution
               |
        Section address maps
               |
      Address-space validation
               |
     Local and import relocation
               |
       Combined patch plan
               |
       Destination preflight
               |
      Controlled buffer writes

## Address and identity model

Numeric target addresses are independent of actual
host buffer pointers.

The initial profile operates within a common numeric
address space.

Package-local and global section identifiers are
preserved alongside consumer and provider identities.

Equal global section identifiers in different
containers do not establish shared section identity.

Assigned section ranges are validated using their
complete section_size, including padding.

Overlapping assigned address ranges, duplicate
patches and overlapping patch destinations are rejected.

## ABS64 semantics

For a local relocation:

    destination = target_base + target_offset
    value       = source_base + source_offset

For an import binding:

    destination = consumer_base + import_offset
    value       = provider_base + symbol_offset

Source offsets and destination ranges are checked
before address arithmetic and buffer modification.

The x86-64 payload representation is little-endian,
independently of the container metadata byte order.

## Patch application

The complete patch plan is validated before any
destination buffer is modified.

Destination buffers are identified by package identity
and local section index.

Numeric address ranges and actual host buffer ranges
are checked for overlap.

The caller must provide valid writable storage,
independent of the input metadata and patch plan.

The implementation preserves all destination bytes
when a preflight validation failure is detected.

This is not a general memory transaction mechanism
and does not provide concurrent-write isolation.

## Validation results

| Test program | Passed | Failed |
|---|---:|---:|
| test_abs64 | 27 | 0 |
| test_address_map | 28 | 0 |
| test_local_relocation | 24 | 0 |
| test_import_relocation | 31 | 0 |
| test_patch_plan | 30 | 0 |
| test_patch_apply | 31 | 0 |
| test_relocation_engine | 25 | 0 |
| test_relocation_graph | 16 | 0 |
| Total | 212 | 0 |

## Transitive integration

The integration experiment constructs eleven mixed
library containers using sections from existing
compiler-generated reference fixtures.

A twelve-library dependency chain is validated.

The final combined plan contains:

- 11 library-local ABS64 relocation patches;
- 24 named import patches;
- 35 total patches.

The complete plan is applied to independent destination
buffers and verified against independently constructed
expected byte sequences.

Negative cases include missing transitive providers,
missing addresses, address conflicts, dependency cycles
and missing destination buffers.

Original and generated container bytes remain unchanged.

## Artifact preservation

- Previous-stage permanent reference artifacts: 177.
- Pre-regression SHA-256 comparisons: 177/177 PASS.
- Post-regression SHA-256 comparisons: 177/177 PASS.
- Combined SHA-256 comparisons: 354/354 PASS.
- New permanent binary reference artifacts: 0.

## Sanitizer validation

- AddressSanitizer: PASS.
- UndefinedBehaviorSanitizer: PASS.
- Leak detection: enabled.
- Sanitized functional checks: 212/212 PASS.
- Sanitizer diagnostic files: 0.
- Standard build restoration: PASS.

The reported standard and sanitizer results are
separate runs of the same functional test suite.

## Reproduction

All compilation and validation must take place
on the owner's local computer.

    make -B check
    ./check_sanitizers.sh

GitHub Actions must not execute automated builds
or tests.

## Scope and limitations

- Initial Linux x86-64 ABS64 profile only.
- General instruction relocation is incomplete.
- Ordinal import resolution is not implemented.
- Shared-section patch coalescing is deferred.
- Full address assignment is a loader responsibility.
- Runtime virtual memory mapping is not implemented.
- Runtime memory protection is not implemented.
- Native payload execution was not performed.
- Arbitrary real-world program compatibility has
  not been established.
- The UEEC base container format remains unchanged.

## Conclusion

The experiment establishes an initial integrated
relocation and import-binding pipeline for the
validated UEEC v3.0 profile.

It provides the address-resolution and patching
foundation required by the future runtime loader.

## Next stage

Stage 15 — Multi-module Linker.

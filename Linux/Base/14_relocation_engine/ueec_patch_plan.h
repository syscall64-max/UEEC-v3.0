#ifndef UEEC_PATCH_PLAN_H
#define UEEC_PATCH_PLAN_H

#include "ueec_import_relocation.h"

typedef enum {
    UEEC_PATCH_LOCAL = 0,
    UEEC_PATCH_IMPORT
} ueec_patch_kind;

typedef enum {
    UEEC_PATCH_PLAN_OK = 0,
    UEEC_PATCH_PLAN_INVALID_ARGUMENT,
    UEEC_PATCH_PLAN_INVALID_RECORD,
    UEEC_PATCH_PLAN_OVERFLOW,
    UEEC_PATCH_PLAN_CONFLICT,
    UEEC_PATCH_PLAN_OUT_OF_MEMORY
} ueec_patch_plan_status;

typedef struct {
    ueec_patch_kind kind;

    ueec_registry_id consumer_id;

    uint16_t destination_local_section;
    uint32_t destination_global_section;
    uint64_t destination_offset;
    uint64_t destination_address;

    ueec_registry_id provider_id;

    uint16_t source_local_section;
    uint32_t source_global_section;
    uint64_t source_offset;

    uint64_t value;

} ueec_patch_record;

typedef struct {
    ueec_registry_id id;

    const ueec_local_relocation_plan *plan;

} ueec_local_plan_entry;

typedef struct {
    size_t count;

    ueec_patch_record *patches;

} ueec_patch_plan;

/*
 * Inputs must be validated relocation plans
 * referring to a common numeric address space.
 *
 * All output patches are sorted by destination address.
 *
 * Overlapping patch destinations are rejected.
 * Shared-section coalescing is not implemented.
 *
 * Result must be zero-initialized.
 * Output remains unchanged on failure.
 *
 * No runtime memory is modified.
 */

ueec_patch_plan_status ueec_patch_plan_build(
    const ueec_local_plan_entry *locals,
    size_t local_count,
    const ueec_import_relocation_plan *imports,
    ueec_patch_plan *result
);

void ueec_patch_plan_destroy(
    ueec_patch_plan *plan
);

#endif

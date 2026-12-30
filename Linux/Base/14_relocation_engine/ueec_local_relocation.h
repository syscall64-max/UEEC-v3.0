#ifndef UEEC_LOCAL_RELOCATION_H
#define UEEC_LOCAL_RELOCATION_H

#include "ueec_address_map.h"
#include "ueec_abs64.h"

typedef enum {
    UEEC_RELOCATION_OK = 0,
    UEEC_RELOCATION_INVALID_ARGUMENT,
    UEEC_RELOCATION_INVALID_METADATA,
    UEEC_RELOCATION_MISSING_ADDRESS,
    UEEC_RELOCATION_INVALID_ADDRESS,
    UEEC_RELOCATION_OVERFLOW,
    UEEC_RELOCATION_OUT_OF_MEMORY
} ueec_relocation_status;

typedef struct {
    uint16_t destination_local_section;
    uint32_t destination_global_section;
    uint64_t destination_offset;
    uint64_t destination_address;

    uint16_t source_local_section;
    uint32_t source_global_section;
    uint64_t source_offset;

    uint64_t value;

} ueec_relocation_patch;

typedef struct {
    const ueec_package_view *package;

    size_t count;

    ueec_relocation_patch *patches;

} ueec_local_relocation_plan;

/*
 * Result must be zero-initialized.
 *
 * The plan owns its patch array.
 * Package data remains borrowed and immutable.
 *
 * No patch is applied during plan construction.
 * Output remains unchanged on failure.
 */

ueec_relocation_status ueec_local_relocation_build(
    const ueec_address_map *map,
    ueec_local_relocation_plan *result
);

void ueec_local_relocation_destroy(
    ueec_local_relocation_plan *plan
);

#endif

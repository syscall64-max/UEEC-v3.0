#ifndef UEEC_PATCH_APPLY_H
#define UEEC_PATCH_APPLY_H

#include "ueec_patch_plan.h"

typedef enum {
    UEEC_APPLY_OK = 0,
    UEEC_APPLY_INVALID_ARGUMENT,
    UEEC_APPLY_INVALID_BUFFER,
    UEEC_APPLY_INVALID_PATCH,
    UEEC_APPLY_MISSING_BUFFER,
    UEEC_APPLY_ADDRESS_MISMATCH,
    UEEC_APPLY_INVALID_OFFSET,
    UEEC_APPLY_OVERLAP,
    UEEC_APPLY_OVERFLOW,
    UEEC_APPLY_OUT_OF_MEMORY
} ueec_apply_status;

typedef struct {
    ueec_registry_id consumer_id;

    uint16_t local_section;
    uint32_t global_section;

    uint64_t address;

    uint8_t *data;
    size_t size;

} ueec_patch_buffer;

/*
 * Buffers must describe valid, writable storage.
 * Their size represents the logical data size.
 *
 * Numeric addresses are independent of host pointers.
 *
 * Input metadata and the plan must not overlap
 * writable buffer storage.
 *
 * All destinations are validated before any write.
 *
 * Shared or overlapping buffers are not supported
 * by this experimental profile.
 */

ueec_apply_status ueec_patch_apply(
    const ueec_patch_plan *plan,
    const ueec_patch_buffer *buffers,
    size_t buffer_count
);

#endif

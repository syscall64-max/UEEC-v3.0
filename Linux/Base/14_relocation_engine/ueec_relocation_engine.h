#ifndef UEEC_RELOCATION_ENGINE_H
#define UEEC_RELOCATION_ENGINE_H

#include "ueec_patch_apply.h"

typedef enum {
    UEEC_ENGINE_OK = 0,
    UEEC_ENGINE_INVALID_ARGUMENT,
    UEEC_ENGINE_BINDING_ERROR,
    UEEC_ENGINE_INVALID_METADATA,
    UEEC_ENGINE_INVALID_ADDRESS,
    UEEC_ENGINE_MISSING_ADDRESS,
    UEEC_ENGINE_ADDRESS_OVERLAP,
    UEEC_ENGINE_PATCH_CONFLICT,
    UEEC_ENGINE_OVERFLOW,
    UEEC_ENGINE_OUT_OF_MEMORY
} ueec_engine_status;

/*
 * Builds the complete patch plan for the root
 * and all reachable library packages.
 *
 * maps[0] describes root.
 * maps[id] describes a registry entry.
 *
 * Assigned resident section ranges must not overlap.
 * Unused or unnecessary addresses may remain absent.
 * Shared-section placement is deferred.
 *
 * Result must be zero-initialized.
 *
 * No runtime memory is modified.
 * Output remains unchanged on failure.
 */

ueec_engine_status ueec_relocation_prepare(
    const ueec_registry *registry,
    const ueec_package_view *root,
    const ueec_address_map *maps,
    size_t map_count,
    ueec_patch_plan *result
);

#endif

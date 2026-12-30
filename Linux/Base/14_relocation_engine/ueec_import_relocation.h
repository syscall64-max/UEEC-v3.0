#ifndef UEEC_IMPORT_RELOCATION_H
#define UEEC_IMPORT_RELOCATION_H

#include "ueec_local_relocation.h"
#include "ueec_binding_plan.h"

typedef struct {
    ueec_registry_id consumer_id;

    uint16_t destination_local_section;
    uint32_t destination_global_section;
    uint64_t destination_offset;
    uint64_t destination_address;

    ueec_registry_id provider_id;

    ueec_symbol_location symbol;

    uint64_t value;

} ueec_import_patch;

typedef struct {
    size_t count;

    ueec_import_patch *patches;

} ueec_import_relocation_plan;

/*
 * maps[0] describes the root package.
 * maps[id] describes the corresponding registry entry.
 *
 * Bindings, registry and maps must describe the same
 * immutable package collection.
 *
 * Unused registry entries may have empty address maps.
 *
 * Result must be zero-initialized.
 * The plan owns its patch array.
 *
 * No runtime memory is modified.
 * Output remains unchanged on failure.
 *
 * Cross-package patch conflicts are validated separately.
 */

ueec_relocation_status ueec_import_relocation_build(
    const ueec_registry *registry,
    const ueec_binding_plan *bindings,
    const ueec_address_map *maps,
    size_t map_count,
    ueec_import_relocation_plan *result
);

void ueec_import_relocation_destroy(
    ueec_import_relocation_plan *plan
);

#endif

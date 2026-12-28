#ifndef UEEC_BINDING_PLAN_H
#define UEEC_BINDING_PLAN_H

#include "ueec_dependency_build.h"
#include "ueec_import_resolve.h"

typedef enum {
    UEEC_BINDING_OK = 0,
    UEEC_BINDING_INVALID_ARGUMENT,
    UEEC_BINDING_INVALID_METADATA,
    UEEC_BINDING_MISSING_LIBRARY,
    UEEC_BINDING_MISSING_SYMBOL,
    UEEC_BINDING_CYCLE,
    UEEC_BINDING_UNSUPPORTED_ORDINAL,
    UEEC_BINDING_AMBIGUOUS_SYMBOL,
    UEEC_BINDING_OUT_OF_MEMORY,
    UEEC_BINDING_OVERFLOW
} ueec_binding_status;

typedef struct {
    ueec_registry_id consumer_id;

    uint16_t destination_local_section;
    uint32_t destination_global_section;
    uint64_t destination_offset;

    ueec_registry_id provider_id;

    ueec_symbol_location symbol;

} ueec_symbol_binding;

typedef struct {
    ueec_dependency_order order;

    size_t count;

    ueec_symbol_binding *bindings;

} ueec_binding_plan;

/*
 * The result must be initialized to zero.
 * The plan owns its allocated binding array.
 *
 * No runtime addresses are calculated.
 * Output remains unchanged on failure.
 */
ueec_binding_status ueec_binding_plan_build(
    const ueec_registry *registry,
    const ueec_package_view *root,
    ueec_binding_plan *result
);

void ueec_binding_plan_destroy(
    ueec_binding_plan *plan
);

#endif

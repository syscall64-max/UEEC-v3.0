#ifndef UEEC_LINK_BINDING_H
#define UEEC_LINK_BINDING_H

#include "ueec_binding_plan.h"

typedef enum {
    UEEC_LINK_BINDING_OK = 0,
    UEEC_LINK_BINDING_INVALID_ARGUMENT,
    UEEC_LINK_BINDING_INVALID_CONTAINER,
    UEEC_LINK_BINDING_INVALID_ROOT,
    UEEC_LINK_BINDING_INVALID_METADATA,
    UEEC_LINK_BINDING_REGISTRY_FULL,
    UEEC_LINK_BINDING_DUPLICATE_LIBRARY,
    UEEC_LINK_BINDING_MISSING_LIBRARY,
    UEEC_LINK_BINDING_MISSING_SYMBOL,
    UEEC_LINK_BINDING_CYCLE,
    UEEC_LINK_BINDING_UNSUPPORTED_ORDINAL,
    UEEC_LINK_BINDING_AMBIGUOUS_SYMBOL,
    UEEC_LINK_BINDING_OVERFLOW,
    UEEC_LINK_BINDING_OUT_OF_MEMORY
} ueec_link_binding_status;

typedef struct {
    bool built;

    uint16_t root_package_index;

    size_t library_count;

    uint16_t library_packages[
        UEEC_REGISTRY_CAPACITY
    ];

    ueec_binding_plan bindings;

} ueec_link_binding;

/*
 * Select a program package by its container index.
 *
 * Register library packages using their internal names.
 *
 * Registry ID 1 corresponds to library_packages[0].
 * Registry ID 0 identifies the selected root.
 *
 * The result owns its binding array.
 * No input pointers are retained.
 *
 * Result must be zero-initialized.
 * Output remains unchanged on failure.
 *
 * No runtime addresses are calculated.
 */

ueec_link_binding_status ueec_link_binding_build(
    const uint8_t *data,
    size_t size,
    uint16_t root_package_index,
    ueec_link_binding *result
);

void ueec_link_binding_destroy(
    ueec_link_binding *binding
);

#endif

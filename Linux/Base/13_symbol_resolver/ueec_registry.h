#ifndef UEEC_REGISTRY_H
#define UEEC_REGISTRY_H

#include "ueec_package_validate.h"

#define UEEC_REGISTRY_CAPACITY 128u

typedef uint16_t ueec_registry_id;

typedef enum {
    UEEC_REGISTRY_OK = 0,
    UEEC_REGISTRY_INVALID_ARGUMENT,
    UEEC_REGISTRY_INVALID_NAME,
    UEEC_REGISTRY_DUPLICATE_NAME,
    UEEC_REGISTRY_FULL,
    UEEC_REGISTRY_NOT_LIBRARY,
    UEEC_REGISTRY_INVALID_METADATA,
    UEEC_REGISTRY_NOT_FOUND
} ueec_registry_status;

typedef struct {
    ueec_name_view name;
    const ueec_package_view *package;
} ueec_registry_entry;

typedef struct {
    size_t count;

    ueec_registry_entry entries[
        UEEC_REGISTRY_CAPACITY
    ];
} ueec_registry;

ueec_registry_status ueec_registry_add(
    ueec_registry *registry,
    const uint8_t *name,
    size_t name_length,
    const ueec_package_view *package,
    ueec_registry_id *result
);

ueec_registry_status ueec_registry_find(
    const ueec_registry *registry,
    const uint8_t *name,
    size_t name_length,
    ueec_registry_id *result
);

ueec_registry_status ueec_registry_get(
    const ueec_registry *registry,
    ueec_registry_id id,
    const ueec_package_view **result
);

#endif

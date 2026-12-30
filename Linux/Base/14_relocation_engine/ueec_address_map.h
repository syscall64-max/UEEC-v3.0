#ifndef UEEC_ADDRESS_MAP_H
#define UEEC_ADDRESS_MAP_H

#include "ueec_package_view.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    UEEC_ADDRESS_OK = 0,
    UEEC_ADDRESS_INVALID_ARGUMENT,
    UEEC_ADDRESS_INVALID_PACKAGE,
    UEEC_ADDRESS_INVALID_SECTION,
    UEEC_ADDRESS_INVALID_SECTION_TYPE,
    UEEC_ADDRESS_INVALID_SIZE,
    UEEC_ADDRESS_OVERFLOW,
    UEEC_ADDRESS_CONFLICT,
    UEEC_ADDRESS_OVERLAP,
    UEEC_ADDRESS_MISSING
} ueec_address_status;

typedef struct {
    const ueec_package_view *package;

    uint64_t addresses[UEEC_MAX_PACKAGE_SECTIONS];

    bool present[UEEC_MAX_PACKAGE_SECTIONS];

} ueec_address_map;

/*
 * The package must reference a validated container.
 * Its lifetime must cover all address map operations.
 *
 * Addresses are supplied by the caller.
 * No memory allocation or mapping is performed.
 */

ueec_address_status ueec_address_map_init(
    ueec_address_map *map,
    const ueec_package_view *package
);

ueec_address_status ueec_address_map_set(
    ueec_address_map *map,
    uint16_t local_section,
    uint64_t address
);

ueec_address_status ueec_address_map_get(
    const ueec_address_map *map,
    uint16_t local_section,
    uint64_t *result
);

#endif

#ifndef UEEC_MAPPING_H
#define UEEC_MAPPING_H

#include "ueec_wire.h"

#define UEEC_MAX_PACKAGE_SECTIONS 64u

typedef struct {
    size_t count;
    uint32_t sections[UEEC_MAX_PACKAGE_SECTIONS];

} ueec_package_section_map;

ueec_wire_status ueec_count_mappings(
    const ueec_package_hdr *packages,
    size_t package_count,
    size_t *result
);

ueec_wire_status ueec_validate_mappings(
    const ueec_package_hdr *packages,
    size_t package_count,
    const ueec_package_info *mappings,
    size_t mapping_count,
    size_t *section_count
);

ueec_wire_status ueec_get_package_sections(
    const ueec_package_hdr *packages,
    size_t package_count,
    const ueec_package_info *mappings,
    size_t mapping_count,
    uint16_t package_index,
    ueec_package_section_map *result
);

#endif

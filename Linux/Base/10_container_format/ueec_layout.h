#ifndef UEEC_LAYOUT_H
#define UEEC_LAYOUT_H

#include "ueec_wire.h"

typedef struct {
    size_t package_headers_offset;
    size_t package_info_offset;
    size_t section_headers_offset;
    size_t name_lengths_offset;
    size_t package_name_indexes_offset;
    size_t name_data_offset;

    size_t section_header_size;
    size_t metadata_size;

} ueec_container_layout;

ueec_wire_status ueec_calculate_layout(
    uint8_t format,
    uint16_t packages,
    uint64_t mappings,
    uint64_t sections,
    uint16_t names,
    uint64_t name_bytes,
    ueec_container_layout *result
);

#endif

#ifndef UEEC_PACKAGE_VIEW_H
#define UEEC_PACKAGE_VIEW_H

#include "ueec_reader.h"

typedef struct {
    uint16_t package_index;
    uint8_t endian;

    ueec_package_hdr package;
    ueec_name_view name;

    size_t section_count;

    uint32_t global_sections[
        UEEC_MAX_PACKAGE_SECTIONS
    ];

    ueec_reader_section sections[
        UEEC_MAX_PACKAGE_SECTIONS
    ];

} ueec_package_view;

/*
 * The container must already be validated by
 * ueec_read_container().
 *
 * Payload pointers borrow the container buffer.
 */

ueec_wire_status ueec_meta_read_package(
    const ueec_reader_view *container,
    uint16_t package_index,
    ueec_package_view *result
);

#endif

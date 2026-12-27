#include "ueec_layout.h"

#include <stdbool.h>

static bool append_table(
    size_t *cursor,
    uint64_t count,
    size_t entry_size,
    size_t *offset
)
{
    if (entry_size == 0)
        return false;

    if (count > (SIZE_MAX - *cursor) / entry_size)
        return false;

    *offset = *cursor;

    *cursor += (size_t)count * entry_size;

    return true;
}

ueec_wire_status ueec_calculate_layout(
    uint8_t format,
    uint16_t packages,
    uint64_t mappings,
    uint64_t sections,
    uint16_t names,
    uint64_t name_bytes,
    ueec_container_layout *result
)
{
    if (!result)
        return UEEC_WIRE_INVALID_ARGUMENT;

    size_t width;

    ueec_wire_status status =
        ueec_format_width(format, &width);

    if (status != UEEC_WIRE_OK)
        return status;

    if (mappings > (uint64_t)packages * 63u)
        return UEEC_WIRE_INVALID_COUNTS;

    if (sections == 0 ||
        (mappings != 0 && sections == 1) ||
        sections - 1 > mappings)
        return UEEC_WIRE_INVALID_COUNTS;

    if (name_bytes > (uint64_t)names * 255u)
        return UEEC_WIRE_INVALID_COUNTS;

    ueec_container_layout layout = {0};

    layout.section_header_size = 2 + 2 * width;

    size_t cursor = UEEC_FILE_HEADER_SIZE;

    if (!append_table(
            &cursor,
            packages,
            UEEC_PACKAGE_HEADER_SIZE,
            &layout.package_headers_offset
        ))
        return UEEC_WIRE_VALUE_OVERFLOW;

    if (!append_table(
            &cursor,
            mappings,
            UEEC_PACKAGE_INFO_SIZE,
            &layout.package_info_offset
        ))
        return UEEC_WIRE_VALUE_OVERFLOW;

    if (!append_table(
            &cursor,
            sections,
            layout.section_header_size,
            &layout.section_headers_offset
        ))
        return UEEC_WIRE_VALUE_OVERFLOW;

    if (!append_table(
            &cursor,
            names,
            1,
            &layout.name_lengths_offset
        ))
        return UEEC_WIRE_VALUE_OVERFLOW;

    if (!append_table(
            &cursor,
            packages,
            2,
            &layout.package_name_indexes_offset
        ))
        return UEEC_WIRE_VALUE_OVERFLOW;

    if (!append_table(
            &cursor,
            name_bytes,
            1,
            &layout.name_data_offset
        ))
        return UEEC_WIRE_VALUE_OVERFLOW;

    uint64_t maximum =
        width == 2 ? UINT16_MAX :
        width == 4 ? UINT32_MAX :
        UINT64_MAX;

    if (cursor > maximum)
        return UEEC_WIRE_VALUE_OVERFLOW;

    layout.metadata_size = cursor;

    *result = layout;

    return UEEC_WIRE_OK;
}

#include "ueec_package_view.h"

#include <stdbool.h>

static bool locate_record(
    size_t size,
    size_t base,
    size_t index,
    size_t width,
    size_t *offset
)
{
    if (base > size ||
        width == 0 ||
        index >= (size - base) / width)
        return false;

    *offset = base + index * width;

    return true;
}

ueec_wire_status ueec_meta_read_package(
    const ueec_reader_view *container,
    uint16_t package_index,
    ueec_package_view *result
)
{
    if (!container ||
        !container->data ||
        !result)
        return UEEC_WIRE_INVALID_ARGUMENT;

    const ueec_reader_metadata *metadata =
        &container->metadata;

    if (package_index >= metadata->header.packages)
        return UEEC_WIRE_INVALID_MAPPING;

    ueec_package_view package = {
        .package_index = package_index,
        .endian = metadata->header.endian,
        .section_count = 1,
        .global_sections = {
            UEEC_HEADER_SECTION_INDEX
        }
    };

    size_t offset;

    if (!locate_record(
            container->size,
            metadata->layout.package_headers_offset,
            package_index,
            UEEC_PACKAGE_HEADER_SIZE,
            &offset
        ))
        return UEEC_WIRE_TRUNCATED;

    ueec_wire_status status =
        ueec_wire_decode_package(
            container->data + offset,
            UEEC_PACKAGE_HEADER_SIZE,
            package.endian,
            &package.package
        );

    if (status != UEEC_WIRE_OK)
        return status;

    if (!locate_record(
            container->size,
            metadata->layout.package_name_indexes_offset,
            package_index,
            2,
            &offset
        ))
        return UEEC_WIRE_TRUNCATED;

    uint16_t name_index;

    status = ueec_wire_decode_name_index(
        container->data + offset,
        2,
        package.endian,
        &name_index
    );

    if (status != UEEC_WIRE_OK)
        return status;

    size_t lengths_offset =
        metadata->layout.name_lengths_offset;

    size_t names_offset =
        metadata->layout.name_data_offset;

    if (lengths_offset > container->size ||
        metadata->header.names >
            container->size - lengths_offset ||
        names_offset > container->size ||
        metadata->name_data_size >
            container->size - names_offset)
        return UEEC_WIRE_TRUNCATED;

    status = ueec_get_name(
        container->data + lengths_offset,
        metadata->header.names,
        container->data + names_offset,
        metadata->name_data_size,
        name_index,
        &package.name
    );

    if (status != UEEC_WIRE_OK)
        return status;

    for (size_t i = 0;
         i < metadata->mapping_count;
         ++i) {

        if (!locate_record(
                container->size,
                metadata->layout.package_info_offset,
                i,
                UEEC_PACKAGE_INFO_SIZE,
                &offset
            ))
            return UEEC_WIRE_TRUNCATED;

        ueec_package_info mapping;

        status = ueec_wire_decode_package_info(
            container->data + offset,
            UEEC_PACKAGE_INFO_SIZE,
            package.endian,
            &mapping
        );

        if (status != UEEC_WIRE_OK)
            return status;

        if (mapping.package != package_index)
            continue;

        if (package.section_count >=
            UEEC_MAX_PACKAGE_SECTIONS)
            return UEEC_WIRE_INVALID_MAPPING;

        if (mapping.section ==
                UEEC_HEADER_SECTION_INDEX ||
            mapping.section >=
                metadata->section_count)
            return UEEC_WIRE_INVALID_MAPPING;

        package.global_sections[
            package.section_count++
        ] = mapping.section;
    }

    if (package.section_count !=
        (size_t)package.package.section_count + 1u)
        return UEEC_WIRE_INVALID_MAPPING;

    for (size_t i = 0;
         i < package.section_count;
         ++i) {

        status = ueec_read_section(
            container,
            package.global_sections[i],
            &package.sections[i]
        );

        if (status != UEEC_WIRE_OK)
            return status;
    }

    if (package.sections[0].header.type !=
        UEEC_SECTION_HEADER)
        return UEEC_WIRE_INVALID_HEADER_SECTION;

    *result = package;

    return UEEC_WIRE_OK;
}

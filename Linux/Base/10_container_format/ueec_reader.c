#include "ueec_reader.h"

#include <stdlib.h>

ueec_wire_status ueec_read_metadata(
    const uint8_t *data,
    size_t size,
    ueec_reader_metadata *result
)
{
    if (!data || !result)
        return UEEC_WIRE_INVALID_ARGUMENT;

    ueec_reader_metadata metadata = {0};

    ueec_wire_status status =
        ueec_wire_decode_header(
            data, size, &metadata.header
        );

    if (status != UEEC_WIRE_OK)
        return status;

    size_t package_count = metadata.header.packages;
    size_t name_count = metadata.header.names;

    uint8_t endian = metadata.header.endian;
    uint8_t format = metadata.header.format;

    ueec_package_hdr *packages = NULL;
    ueec_package_info *mappings = NULL;
    uint16_t *indexes = NULL;

    size_t offset = UEEC_FILE_HEADER_SIZE;

    if (package_count >
        (size - offset) / UEEC_PACKAGE_HEADER_SIZE)
        return UEEC_WIRE_TRUNCATED;

    if (package_count != 0) {

        packages = calloc(
            package_count, sizeof(*packages)
        );

        if (!packages) {
            status = UEEC_WIRE_OUT_OF_MEMORY;
            goto cleanup;
        }
    }

    for (size_t i = 0; i < package_count; ++i) {

        status = ueec_wire_decode_package(
            data + offset,
            size - offset,
            endian,
            &packages[i]
        );

        if (status != UEEC_WIRE_OK)
            goto cleanup;

        offset += UEEC_PACKAGE_HEADER_SIZE;
    }

    status = ueec_count_mappings(
        packages,
        package_count,
        &metadata.mapping_count
    );

    if (status != UEEC_WIRE_OK)
        goto cleanup;

    if (metadata.mapping_count >
        (size - offset) / UEEC_PACKAGE_INFO_SIZE) {

        status = UEEC_WIRE_TRUNCATED;
        goto cleanup;
    }

    if (metadata.mapping_count != 0) {

        mappings = calloc(
            metadata.mapping_count,
            sizeof(*mappings)
        );

        if (!mappings) {
            status = UEEC_WIRE_OUT_OF_MEMORY;
            goto cleanup;
        }
    }

    for (size_t i = 0;
         i < metadata.mapping_count;
         ++i) {

        status = ueec_wire_decode_package_info(
            data + offset,
            size - offset,
            endian,
            &mappings[i]
        );

        if (status != UEEC_WIRE_OK)
            goto cleanup;

        offset += UEEC_PACKAGE_INFO_SIZE;
    }

    status = ueec_validate_mappings(
        packages,
        package_count,
        mappings,
        metadata.mapping_count,
        &metadata.section_count
    );

    if (status != UEEC_WIRE_OK)
        goto cleanup;

    ueec_container_layout preliminary;

    status = ueec_calculate_layout(
        format,
        metadata.header.packages,
        metadata.mapping_count,
        metadata.section_count,
        metadata.header.names,
        0,
        &preliminary
    );

    if (status != UEEC_WIRE_OK)
        goto cleanup;

    if (preliminary.metadata_size > size) {

        status = UEEC_WIRE_TRUNCATED;
        goto cleanup;
    }

    const uint8_t *lengths =
        data + preliminary.name_lengths_offset;

    status = ueec_name_data_size(
        lengths,
        name_count,
        &metadata.name_data_size
    );

    if (status != UEEC_WIRE_OK)
        goto cleanup;

    status = ueec_calculate_layout(
        format,
        metadata.header.packages,
        metadata.mapping_count,
        metadata.section_count,
        metadata.header.names,
        metadata.name_data_size,
        &metadata.layout
    );

    if (status != UEEC_WIRE_OK)
        goto cleanup;

    if (metadata.layout.metadata_size > size) {

        status = UEEC_WIRE_TRUNCATED;
        goto cleanup;
    }

    if (package_count != 0) {

        indexes = calloc(
            package_count, sizeof(*indexes)
        );

        if (!indexes) {
            status = UEEC_WIRE_OUT_OF_MEMORY;
            goto cleanup;
        }
    }

    offset = metadata.layout.package_name_indexes_offset;

    for (size_t i = 0; i < package_count; ++i) {

        status = ueec_wire_decode_name_index(
            data + offset,
            size - offset,
            endian,
            &indexes[i]
        );

        if (status != UEEC_WIRE_OK)
            goto cleanup;

        offset += 2;
    }

    status = ueec_validate_names(
        lengths,
        name_count,
        indexes,
        package_count,
        data + metadata.layout.name_data_offset,
        metadata.name_data_size
    );

    if (status != UEEC_WIRE_OK)
        goto cleanup;

    *result = metadata;

cleanup:
    free(indexes);
    free(mappings);
    free(packages);

    return status;
}

static ueec_wire_status read_section_header_at(
    const ueec_reader_view *view,
    size_t index,
    ueec_sh64 *result
)
{
    if (index >= view->metadata.section_count)
        return UEEC_WIRE_INVALID_SECTION_INDEX;

    size_t width;

    ueec_wire_status status =
        ueec_wire_section_header_size(
            view->metadata.header.format,
            &width
        );

    if (status != UEEC_WIRE_OK)
        return status;

    size_t base =
        view->metadata.layout.section_headers_offset;

    if (base > view->size ||
        index >= (view->size - base) / width)
        return UEEC_WIRE_TRUNCATED;

    size_t offset = base + index * width;

    return ueec_wire_decode_section_header(
        view->data + offset,
        view->size - offset,
        view->metadata.header.endian,
        view->metadata.header.format,
        result
    );
}

static ueec_wire_status read_section_at_cursor(
    const ueec_reader_view *view,
    size_t index,
    size_t *cursor,
    ueec_reader_section *result
)
{
    ueec_reader_section section = {0};

    ueec_wire_status status =
        read_section_header_at(
            view, index, &section.header
        );

    if (status != UEEC_WIRE_OK)
        return status;

    if (index == 0) {

        if (section.header.type != UEEC_SECTION_HEADER ||
            section.header.data_size !=
                view->metadata.layout.metadata_size)
            return UEEC_WIRE_INVALID_HEADER_SECTION;

    } else {

        if (section.header.type == UEEC_SECTION_HEADER)
            return UEEC_WIRE_INVALID_HEADER_SECTION;
    }

    status = ueec_get_section_storage(
        &section.header,
        &section.storage
    );

    if (status != UEEC_WIRE_OK)
        return status;

    if (*cursor > view->size ||
        section.storage.file_size > view->size - *cursor)
        return UEEC_WIRE_TRUNCATED;

    section.file_offset = *cursor;

    if (section.storage.file_size != 0)
        section.payload = view->data + *cursor;

    *cursor += (size_t)section.storage.file_size;

    if (result)
        *result = section;

    return UEEC_WIRE_OK;
}

static ueec_wire_status validate_reader_entries(
    const ueec_reader_view *view
)
{
    size_t count = view->metadata.header.packages;

    if (count == 0)
        return UEEC_WIRE_OK;

    uint8_t *states = calloc(count, sizeof(*states));

    if (!states)
        return UEEC_WIRE_OUT_OF_MEMORY;

    ueec_wire_status status = UEEC_WIRE_OK;

    size_t offset =
        view->metadata.layout.package_headers_offset;

    uint8_t endian = view->metadata.header.endian;

    for (size_t i = 0; i < count; ++i) {

        ueec_package_hdr package;

        status = ueec_wire_decode_package(
            view->data + offset,
            view->size - offset,
            endian,
            &package
        );

        if (status != UEEC_WIRE_OK)
            goto cleanup;

        if (package.program) {

            if (package.section_count == 0) {
                status = UEEC_WIRE_INVALID_ENTRY;
                goto cleanup;
            }

            states[i] = 1;
        }

        offset += UEEC_PACKAGE_HEADER_SIZE;
    }

    offset = view->metadata.layout.package_info_offset;

    for (size_t i = 0;
         i < view->metadata.mapping_count;
         ++i) {

        ueec_package_info info;

        status = ueec_wire_decode_package_info(
            view->data + offset,
            view->size - offset,
            endian,
            &info
        );

        if (status != UEEC_WIRE_OK)
            goto cleanup;

        if (info.package >= count) {
            status = UEEC_WIRE_INVALID_MAPPING;
            goto cleanup;
        }

        if (states[info.package] == 1) {

            ueec_sh64 section;

            status = read_section_header_at(
                view, info.section, &section
            );

            if (status != UEEC_WIRE_OK)
                goto cleanup;

            if (section.type != UEEC_SECTION_CODE ||
                section.data_size == 0) {

                status = UEEC_WIRE_INVALID_ENTRY;
                goto cleanup;
            }

            states[info.package] = 2;
        }

        offset += UEEC_PACKAGE_INFO_SIZE;
    }

    for (size_t i = 0; i < count; ++i) {

        if (states[i] == 1) {
            status = UEEC_WIRE_INVALID_ENTRY;
            goto cleanup;
        }
    }

cleanup:
    free(states);

    return status;
}

ueec_wire_status ueec_read_container(
    const uint8_t *data,
    size_t size,
    ueec_reader_view *result
)
{
    if (!data || !result)
        return UEEC_WIRE_INVALID_ARGUMENT;

    ueec_reader_view view = {
        .data = data,
        .size = size
    };

    ueec_wire_status status =
        ueec_read_metadata(
            data, size, &view.metadata
        );

    if (status != UEEC_WIRE_OK)
        return status;

    size_t cursor = 0;

    for (size_t i = 0;
         i < view.metadata.section_count;
         ++i) {

        status = read_section_at_cursor(
            &view, i, &cursor, NULL
        );

        if (status != UEEC_WIRE_OK)
            return status;
    }

    if (cursor != size)
        return UEEC_WIRE_TRAILING_DATA;

    status = validate_reader_entries(&view);

    if (status != UEEC_WIRE_OK)
        return status;

    *result = view;

    return UEEC_WIRE_OK;
}

ueec_wire_status ueec_read_section(
    const ueec_reader_view *view,
    size_t index,
    ueec_reader_section *result
)
{
    if (!view || !view->data || !result)
        return UEEC_WIRE_INVALID_ARGUMENT;

    if (index >= view->metadata.section_count)
        return UEEC_WIRE_INVALID_SECTION_INDEX;

    size_t cursor = 0;

    for (size_t i = 0; i <= index; ++i) {

        ueec_wire_status status =
            read_section_at_cursor(
                view,
                i,
                &cursor,
                i == index ? result : NULL
            );

        if (status != UEEC_WIRE_OK)
            return status;
    }

    return UEEC_WIRE_OK;
}

ueec_wire_status ueec_read_next_section(
    const ueec_reader_view *view,
    ueec_section_iterator *iterator,
    ueec_reader_section *result
)
{
    if (!view || !view->data || !iterator || !result)
        return UEEC_WIRE_INVALID_ARGUMENT;

    if (iterator->next_index >= view->metadata.section_count)
        return UEEC_WIRE_INVALID_SECTION_INDEX;

    size_t cursor = iterator->file_cursor;

    ueec_wire_status status =
        read_section_at_cursor(
            view,
            iterator->next_index,
            &cursor,
            result
        );

    if (status != UEEC_WIRE_OK)
        return status;

    iterator->file_cursor = cursor;
    ++iterator->next_index;

    return UEEC_WIRE_OK;
}

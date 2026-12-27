#include "ueec_writer.h"

#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

static ueec_wire_status validate_entry_sections(
    const ueec_writer_input *input
)
{
    bool has_program = false;

    for (size_t i = 0; i < input->package_count; ++i) {

        const ueec_package_hdr *package =
            &input->packages[i];

        if (!package->program)
            continue;

        has_program = true;

        if (package->section_count == 0)
            return UEEC_WIRE_INVALID_ENTRY;
    }

    if (!has_program)
        return UEEC_WIRE_OK;

    uint8_t *seen = calloc(
        input->package_count, sizeof(*seen)
    );

    if (!seen)
        return UEEC_WIRE_OUT_OF_MEMORY;

    ueec_wire_status status = UEEC_WIRE_OK;

    for (size_t i = 0; i < input->mapping_count; ++i) {

        uint16_t package =
            input->mappings[i].package;

        if (seen[package] ||
            !input->packages[package].program)
            continue;

        uint32_t index =
            input->mappings[i].section;

        const ueec_sh64 *section =
            &input->sections[index].header;

        if (section->type != UEEC_SECTION_CODE ||
            section->data_size == 0) {

            status = UEEC_WIRE_INVALID_ENTRY;
            break;
        }

        seen[package] = 1;
    }

    free(seen);

    return status;
}

ueec_wire_status ueec_prepare_container(
    const ueec_writer_input *input,
    ueec_writer_plan *result
)
{
    if (!input || !result)
        return UEEC_WIRE_INVALID_ARGUMENT;

    if (input->package_count != input->header.packages ||
        input->name_count != input->header.names ||
        input->name_index_count != input->package_count)
        return UEEC_WIRE_INVALID_COUNTS;

    if (!input->sections ||
        input->section_count == 0)
        return UEEC_WIRE_INVALID_HEADER_SECTION;

    uint8_t bytes[UEEC_SH64_SIZE];

    ueec_wire_status status =
        ueec_wire_encode_header(
            bytes, sizeof(bytes), &input->header
        );

    if (status != UEEC_WIRE_OK)
        return status;

    size_t section_count;

    status = ueec_validate_mappings(
        input->packages,
        input->package_count,
        input->mappings,
        input->mapping_count,
        &section_count
    );

    if (status != UEEC_WIRE_OK)
        return status;

    if (section_count != input->section_count)
        return UEEC_WIRE_INVALID_COUNTS;

    status = ueec_validate_names(
        input->name_lengths,
        input->name_count,
        input->name_indexes,
        input->package_count,
        input->name_data,
        input->name_data_size
    );

    if (status != UEEC_WIRE_OK)
        return status;

    ueec_writer_plan plan = {0};

    status = ueec_calculate_layout(
        input->header.format,
        input->header.packages,
        input->mapping_count,
        input->section_count,
        input->header.names,
        input->name_data_size,
        &plan.layout
    );

    if (status != UEEC_WIRE_OK)
        return status;

    size_t file_size = 0;

    for (size_t i = 0; i < input->section_count; ++i) {

        const ueec_writer_section *section =
            &input->sections[i];

        const ueec_sh64 *header = &section->header;

        status = ueec_wire_encode_section_header(
            bytes, sizeof(bytes),
            input->header.endian,
            input->header.format,
            header
        );

        if (status != UEEC_WIRE_OK)
            return status;

        ueec_section_storage storage;

        status = ueec_get_section_storage(
            header, &storage
        );

        if (status != UEEC_WIRE_OK)
            return status;

        if (i == 0) {

            if (header->type != UEEC_SECTION_HEADER ||
                header->data_size != plan.layout.metadata_size)
                return UEEC_WIRE_INVALID_HEADER_SECTION;

            if (section->payload_size != 0)
                return UEEC_WIRE_INVALID_PAYLOAD;

        } else {

            if (header->type == UEEC_SECTION_HEADER)
                return UEEC_WIRE_INVALID_HEADER_SECTION;

            if (section->payload_size != storage.file_data_size)
                return UEEC_WIRE_INVALID_PAYLOAD;

            if (section->payload_size != 0 &&
                !section->payload)
                return UEEC_WIRE_INVALID_PAYLOAD;
        }

        if (storage.file_size > SIZE_MAX - file_size)
            return UEEC_WIRE_VALUE_OVERFLOW;

        file_size += (size_t)storage.file_size;
    }

    status = validate_entry_sections(input);

    if (status != UEEC_WIRE_OK)
        return status;

    plan.file_size = file_size;

    *result = plan;

    return UEEC_WIRE_OK;
}

ueec_wire_status ueec_write_container(
    const ueec_writer_input *input,
    uint8_t *data,
    size_t capacity,
    size_t *written
)
{
    if (!input || !data || !written)
        return UEEC_WIRE_INVALID_ARGUMENT;

    ueec_writer_plan plan;

    ueec_wire_status status =
        ueec_prepare_container(input, &plan);

    if (status != UEEC_WIRE_OK)
        return status;

    if (capacity < plan.file_size)
        return UEEC_WIRE_TRUNCATED;

    memset(data, 0, plan.file_size);

    uint8_t endian = input->header.endian;
    uint8_t format = input->header.format;

    status = ueec_wire_encode_header(
        data, plan.file_size, &input->header
    );

    if (status != UEEC_WIRE_OK)
        return status;

    size_t offset = plan.layout.package_headers_offset;

    for (size_t i = 0; i < input->package_count; ++i) {

        status = ueec_wire_encode_package(
            data + offset,
            plan.file_size - offset,
            endian,
            &input->packages[i]
        );

        if (status != UEEC_WIRE_OK)
            return status;

        offset += UEEC_PACKAGE_HEADER_SIZE;
    }

    offset = plan.layout.package_info_offset;

    for (size_t i = 0; i < input->mapping_count; ++i) {

        status = ueec_wire_encode_package_info(
            data + offset,
            plan.file_size - offset,
            endian,
            &input->mappings[i]
        );

        if (status != UEEC_WIRE_OK)
            return status;

        offset += UEEC_PACKAGE_INFO_SIZE;
    }

    offset = plan.layout.section_headers_offset;

    for (size_t i = 0; i < input->section_count; ++i) {

        status = ueec_wire_encode_section_header(
            data + offset,
            plan.file_size - offset,
            endian,
            format,
            &input->sections[i].header
        );

        if (status != UEEC_WIRE_OK)
            return status;

        offset += plan.layout.section_header_size;
    }

    if (input->name_count != 0) {

        memcpy(
            data + plan.layout.name_lengths_offset,
            input->name_lengths,
            input->name_count
        );
    }

    offset = plan.layout.package_name_indexes_offset;

    for (size_t i = 0; i < input->name_index_count; ++i) {

        status = ueec_wire_encode_name_index(
            data + offset,
            plan.file_size - offset,
            endian,
            input->name_indexes[i]
        );

        if (status != UEEC_WIRE_OK)
            return status;

        offset += 2;
    }

    if (input->name_data_size != 0) {

        memcpy(
            data + plan.layout.name_data_offset,
            input->name_data,
            input->name_data_size
        );
    }

    offset = (size_t)
        input->sections[0].header.section_size;

    for (size_t i = 1; i < input->section_count; ++i) {

        const ueec_writer_section *section =
            &input->sections[i];

        ueec_section_storage storage;

        status = ueec_get_section_storage(
            &section->header, &storage
        );

        if (status != UEEC_WIRE_OK)
            return status;

        if (section->payload_size != 0) {

            memcpy(
                data + offset,
                section->payload,
                section->payload_size
            );
        }

        offset += (size_t)storage.file_size;
    }

    *written = plan.file_size;

    return UEEC_WIRE_OK;
}

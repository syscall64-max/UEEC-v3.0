#include "ueec_link_container.h"

#include <stdlib.h>

static ueec_link_container_status from_mapping(
    ueec_link_mapping_status status
)
{
    switch (status) {

    case UEEC_LINK_MAPPING_OK:
        return UEEC_LINK_CONTAINER_OK;

    case UEEC_LINK_MAPPING_OVERFLOW:
        return UEEC_LINK_CONTAINER_OVERFLOW;

    case UEEC_LINK_MAPPING_OUT_OF_MEMORY:
        return UEEC_LINK_CONTAINER_OUT_OF_MEMORY;

    default:
        return UEEC_LINK_CONTAINER_INVALID_INPUT;
    }
}

static ueec_link_container_status from_names(
    ueec_link_names_status status
)
{
    switch (status) {

    case UEEC_LINK_NAMES_OK:
        return UEEC_LINK_CONTAINER_OK;

    case UEEC_LINK_NAMES_DUPLICATE_NAME:
        return UEEC_LINK_CONTAINER_DUPLICATE_NAME;

    case UEEC_LINK_NAMES_OVERFLOW:
        return UEEC_LINK_CONTAINER_OVERFLOW;

    case UEEC_LINK_NAMES_OUT_OF_MEMORY:
        return UEEC_LINK_CONTAINER_OUT_OF_MEMORY;

    default:
        return UEEC_LINK_CONTAINER_INVALID_INPUT;
    }
}

static ueec_link_container_status from_wire(
    ueec_wire_status status
)
{
    switch (status) {

    case UEEC_WIRE_OK:
        return UEEC_LINK_CONTAINER_OK;

    case UEEC_WIRE_VALUE_OVERFLOW:
        return UEEC_LINK_CONTAINER_OVERFLOW;

    case UEEC_WIRE_OUT_OF_MEMORY:
        return UEEC_LINK_CONTAINER_OUT_OF_MEMORY;

    default:
        return UEEC_LINK_CONTAINER_INVALID_OUTPUT;
    }
}

static ueec_wire_status prepare_layout(
    ueec_writer_input *input,
    ueec_container_layout *result
)
{
    for (;;) {

        ueec_wire_status status =
            ueec_calculate_layout(
                input->header.format,
                input->header.packages,
                input->mapping_count,
                input->section_count,
                input->header.names,
                input->name_data_size,
                result
            );

        if (status == UEEC_WIRE_OK)
            return status;

        if (status != UEEC_WIRE_VALUE_OVERFLOW ||
            input->header.format == UEEC_FORMAT_64)
            return status;

        ++input->header.format;
    }
}

void ueec_link_container_destroy(
    ueec_link_container *container
)
{
    if (!container)
        return;

    free(container->data);

    *container = (ueec_link_container){0};
}

ueec_link_container_status ueec_link_container_build(
    const ueec_link_input *inputs,
    size_t count,
    ueec_link_container *result
)
{
    if (!inputs || !result ||
        count == 0 ||
        count > UINT16_MAX ||
        result->data ||
        result->size)
        return UEEC_LINK_CONTAINER_INVALID_ARGUMENT;

    uint8_t endian =
        inputs[0].container.metadata.header.endian;

    uint8_t format = UEEC_FORMAT_16;

    for (size_t i = 0; i < count; ++i) {

        const ueec_hdr *header =
            &inputs[i].container.metadata.header;

        if (header->version != UEEC_VERSION ||
            header->format > UEEC_FORMAT_64 ||
            inputs[i].package.endian != header->endian)
            return UEEC_LINK_CONTAINER_INVALID_INPUT;

        /*
         * Metadata payloads are copied unchanged.
         * Their byte order therefore must agree.
         */

        if (header->endian != endian)
            return UEEC_LINK_CONTAINER_ENDIAN_MISMATCH;

        if (header->format > format)
            format = header->format;
    }

    ueec_link_mapping mapping = {0};

    ueec_link_names names = {0};

    ueec_link_container output = {0};

    ueec_link_container_status status =
        from_mapping(
            ueec_link_mapping_build(
                inputs, count, &mapping
            )
        );

    if (status != UEEC_LINK_CONTAINER_OK)
        goto done;

    status = from_names(
        ueec_link_names_build(
            inputs, count, &names
        )
    );

    if (status != UEEC_LINK_CONTAINER_OK)
        goto done;

    ueec_writer_input input = {
        .header = {
            .magic = UEEC_MAGIC_INIT,
            .version = UEEC_VERSION,
            .endian = endian,
            .format = format,
            .packages = (uint16_t)mapping.package_count,
            .names = (uint16_t)names.name_count
        },

        .packages = mapping.packages,
        .package_count = mapping.package_count,

        .mappings = mapping.mappings,
        .mapping_count = mapping.mapping_count,

        .sections = mapping.sections,
        .section_count = mapping.section_count,

        .name_lengths = names.lengths,
        .name_count = names.name_count,

        .name_indexes = names.indexes,
        .name_index_count = names.index_count,

        .name_data = names.data,
        .name_data_size = names.data_size
    };

    ueec_container_layout layout;

    status = from_wire(
        prepare_layout(
            &input, &layout
        )
    );

    if (status != UEEC_LINK_CONTAINER_OK)
        goto done;

    /*
     * The new HEADER contains the complete
     * multi-package metadata tables.
     */

    mapping.sections[0].header.data_size =
        layout.metadata_size;

    mapping.sections[0].header.section_size =
        layout.metadata_size;

    ueec_writer_plan plan;

    status = from_wire(
        ueec_prepare_container(
            &input, &plan
        )
    );

    if (status != UEEC_LINK_CONTAINER_OK)
        goto done;

    output.data = malloc(plan.file_size);

    if (!output.data) {

        status = UEEC_LINK_CONTAINER_OUT_OF_MEMORY;

        goto done;
    }

    size_t written;

    status = from_wire(
        ueec_write_container(
            &input,
            output.data,
            plan.file_size,
            &written
        )
    );

    if (status != UEEC_LINK_CONTAINER_OK)
        goto done;

    if (written != plan.file_size) {

        status = UEEC_LINK_CONTAINER_INVALID_OUTPUT;

        goto done;
    }

    output.size = written;

    /*
     * Validate the complete serialized result
     * with the existing Stage 10 reader.
     */

    ueec_reader_view verified;

    status = from_wire(
        ueec_read_container(
            output.data,
            output.size,
            &verified
        )
    );

    if (status != UEEC_LINK_CONTAINER_OK)
        goto done;

    if (verified.metadata.header.packages !=
            mapping.package_count ||
        verified.metadata.header.names !=
            names.name_count ||
        verified.metadata.mapping_count !=
            mapping.mapping_count ||
        verified.metadata.section_count !=
            mapping.section_count ||
        verified.metadata.header.format !=
            input.header.format ||
        verified.metadata.header.endian != endian) {

        status = UEEC_LINK_CONTAINER_INVALID_OUTPUT;

        goto done;
    }

    *result = output;

    output = (ueec_link_container){0};

done:

    ueec_link_container_destroy(&output);
    ueec_link_names_destroy(&names);
    ueec_link_mapping_destroy(&mapping);

    return status;
}

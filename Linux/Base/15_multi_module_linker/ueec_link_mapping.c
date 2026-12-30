#include "ueec_link_mapping.h"

#include <stdlib.h>

static bool valid_input(
    const ueec_link_input *input
)
{
    const ueec_package_view *package =
        &input->package;

    if (!input->container.data ||
        input->container.metadata.header.packages != 1 ||
        package->package_index != 0 ||
        package->section_count == 0 ||
        package->section_count >
            UEEC_MAX_PACKAGE_SECTIONS ||
        package->section_count !=
            (size_t)package->package.section_count + 1u ||
        package->section_count !=
            input->container.metadata.section_count ||
        package->global_sections[0] != 0 ||
        package->sections[0].header.type !=
            UEEC_SECTION_HEADER)
        return false;

    bool seen[UEEC_MAX_PACKAGE_SECTIONS] = {
        true
    };

    for (size_t i = 1;
         i < package->section_count;
         ++i) {

        uint32_t global =
            package->global_sections[i];

        if (global == 0 ||
            global >= package->section_count ||
            seen[global])
            return false;

        seen[global] = true;

        const ueec_reader_section *section =
            &package->sections[i];

        if (section->header.type ==
                UEEC_SECTION_HEADER)
            return false;

        ueec_section_storage storage;

        if (ueec_get_section_storage(
                &section->header,
                &storage
            ) != UEEC_WIRE_OK)
            return false;

        size_t payload_size =
            (size_t)storage.file_data_size;

        if ((uint64_t)payload_size !=
                storage.file_data_size ||
            storage.file_data_size !=
                section->storage.file_data_size ||
            (payload_size && !section->payload))
            return false;
    }

    return true;
}

void ueec_link_mapping_destroy(
    ueec_link_mapping *mapping
)
{
    if (!mapping)
        return;

    free(mapping->packages);
    free(mapping->mappings);
    free(mapping->sections);

    *mapping = (ueec_link_mapping){0};
}

ueec_link_mapping_status ueec_link_mapping_build(
    const ueec_link_input *inputs,
    size_t count,
    ueec_link_mapping *result
)
{
    if (!inputs || !result ||
        count == 0 ||
        count > UINT16_MAX ||
        result->package_count ||
        result->packages ||
        result->mapping_count ||
        result->mappings ||
        result->section_count ||
        result->sections)
        return UEEC_LINK_MAPPING_INVALID_ARGUMENT;

    size_t total = 0;

    for (size_t i = 0; i < count; ++i) {

        if (!valid_input(&inputs[i]))
            return UEEC_LINK_MAPPING_INVALID_INPUT;

        size_t local =
            inputs[i].package.section_count - 1;

        if (local > SIZE_MAX - total)
            return UEEC_LINK_MAPPING_OVERFLOW;

        total += local;

        if (total > UINT32_MAX)
            return UEEC_LINK_MAPPING_OVERFLOW;
    }

    if (total == SIZE_MAX ||
        count > SIZE_MAX / sizeof(ueec_package_hdr) ||
        total > SIZE_MAX / sizeof(ueec_package_info) ||
        total + 1 >
            SIZE_MAX / sizeof(ueec_writer_section))
        return UEEC_LINK_MAPPING_OVERFLOW;

    ueec_link_mapping mapping = {
        .package_count = count,
        .mapping_count = total,
        .section_count = total + 1
    };

    mapping.packages = malloc(
        count * sizeof(*mapping.packages)
    );

    if (total != 0) {

        mapping.mappings = malloc(
            total * sizeof(*mapping.mappings)
        );
    }

    mapping.sections = calloc(
        mapping.section_count,
        sizeof(*mapping.sections)
    );

    if (!mapping.packages ||
        (total && !mapping.mappings) ||
        !mapping.sections) {

        ueec_link_mapping_destroy(&mapping);

        return UEEC_LINK_MAPPING_OUT_OF_MEMORY;
    }

    /*
     * Shared container HEADER.
     */

    mapping.sections[0].header.type =
        UEEC_SECTION_HEADER;

    size_t next = 0;

    for (size_t i = 0; i < count; ++i) {

        const ueec_package_view *package =
            &inputs[i].package;

        mapping.packages[i] =
            package->package;

        for (size_t j = 1;
             j < package->section_count;
             ++j) {

            const ueec_reader_section *source =
                &package->sections[j];

            size_t global = next + 1;

            mapping.mappings[next] =
                (ueec_package_info) {
                    .package = (uint16_t)i,
                    .section = (uint32_t)global
                };

            size_t payload_size =
                (size_t)source->storage.file_data_size;

            mapping.sections[global] =
                (ueec_writer_section) {
                    .header = source->header,
                    .payload = payload_size
                        ? source->payload
                        : NULL,
                    .payload_size = payload_size
                };

            ++next;
        }
    }

    size_t verified_sections;

    ueec_wire_status validation =
        ueec_validate_mappings(
            mapping.packages,
            mapping.package_count,
            mapping.mappings,
            mapping.mapping_count,
            &verified_sections
        );

    if (validation != UEEC_WIRE_OK ||
        verified_sections != mapping.section_count) {

        ueec_link_mapping_destroy(&mapping);

        return validation == UEEC_WIRE_OUT_OF_MEMORY
            ? UEEC_LINK_MAPPING_OUT_OF_MEMORY
            : UEEC_LINK_MAPPING_INVALID_INPUT;
    }

    *result = mapping;

    return UEEC_LINK_MAPPING_OK;
}

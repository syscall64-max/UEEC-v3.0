#include "ueec_mapping.h"

#include <stdlib.h>

ueec_wire_status ueec_count_mappings(
    const ueec_package_hdr *packages,
    size_t package_count,
    size_t *result
)
{
    if (!result || (!packages && package_count != 0))
        return UEEC_WIRE_INVALID_ARGUMENT;

    if (package_count > UINT16_MAX)
        return UEEC_WIRE_INVALID_COUNTS;

    size_t count = 0;

    for (size_t i = 0; i < package_count; ++i) {

        size_t local = packages[i].section_count;

        if (local > SIZE_MAX - count)
            return UEEC_WIRE_VALUE_OVERFLOW;

        count += local;
    }

    *result = count;

    return UEEC_WIRE_OK;
}

ueec_wire_status ueec_validate_mappings(
    const ueec_package_hdr *packages,
    size_t package_count,
    const ueec_package_info *mappings,
    size_t mapping_count,
    size_t *section_count
)
{
    if (!section_count ||
        (!mappings && mapping_count != 0))
        return UEEC_WIRE_INVALID_ARGUMENT;

    size_t expected;

    ueec_wire_status status =
        ueec_count_mappings(
            packages, package_count, &expected
        );

    if (status != UEEC_WIRE_OK)
        return status;

    if (mapping_count != expected)
        return UEEC_WIRE_INVALID_COUNTS;

    if (mapping_count == 0) {
        *section_count = 1;
        return UEEC_WIRE_OK;
    }

    uint8_t *counts = calloc(
        package_count, sizeof(*counts)
    );

    uint8_t *seen = calloc(
        mapping_count / 8 + 1, sizeof(*seen)
    );

    if (!counts || !seen) {
        free(counts);
        free(seen);
        return UEEC_WIRE_OUT_OF_MEMORY;
    }

    size_t maximum = 0;
    size_t distinct = 0;

    status = UEEC_WIRE_INVALID_MAPPING;

    for (size_t i = 0; i < mapping_count; ++i) {

        uint16_t package = mappings[i].package;
        uint32_t section = mappings[i].section;

        if (package >= package_count)
            goto cleanup;

        if (section == UEEC_HEADER_SECTION_INDEX ||
            section > mapping_count)
            goto cleanup;

        if (counts[package] >=
            packages[package].section_count)
            goto cleanup;

        ++counts[package];

        size_t byte = (size_t)section / 8;

        uint8_t mask = (uint8_t)(
            1u << (section % 8)
        );

        if (!(seen[byte] & mask)) {
            seen[byte] |= mask;
            ++distinct;
        }

        if (section > maximum)
            maximum = section;
    }

    for (size_t i = 0; i < package_count; ++i) {

        if (counts[i] != packages[i].section_count)
            goto cleanup;
    }

    if (distinct != maximum)
        goto cleanup;

    if (maximum == SIZE_MAX) {
        status = UEEC_WIRE_VALUE_OVERFLOW;
        goto cleanup;
    }

    *section_count = maximum + 1;

    status = UEEC_WIRE_OK;

cleanup:
    free(seen);
    free(counts);

    return status;
}

ueec_wire_status ueec_get_package_sections(
    const ueec_package_hdr *packages,
    size_t package_count,
    const ueec_package_info *mappings,
    size_t mapping_count,
    uint16_t package_index,
    ueec_package_section_map *result
)
{
    if (!result)
        return UEEC_WIRE_INVALID_ARGUMENT;

    if (package_index >= package_count)
        return UEEC_WIRE_INVALID_MAPPING;

    size_t section_count;

    ueec_wire_status status =
        ueec_validate_mappings(
            packages,
            package_count,
            mappings,
            mapping_count,
            &section_count
        );

    if (status != UEEC_WIRE_OK)
        return status;

    ueec_package_section_map map = {
        .count = 1,
        .sections = { UEEC_HEADER_SECTION_INDEX }
    };

    for (size_t i = 0; i < mapping_count; ++i) {

        if (mappings[i].package != package_index)
            continue;

        if (map.count >= UEEC_MAX_PACKAGE_SECTIONS)
            return UEEC_WIRE_INVALID_MAPPING;

        map.sections[map.count++] =
            mappings[i].section;
    }

    *result = map;

    return UEEC_WIRE_OK;
}

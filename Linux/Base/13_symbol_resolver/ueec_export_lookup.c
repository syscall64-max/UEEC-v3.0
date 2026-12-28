#include "ueec_export_lookup.h"

#include <stdlib.h>
#include <string.h>

static int compare_names(
    const uint8_t *a,
    size_t a_length,
    const uint8_t *b,
    size_t b_length
)
{
    size_t common =
        a_length < b_length ? a_length : b_length;

    int comparison = memcmp(a, b, common);

    if (comparison != 0)
        return comparison;

    return (a_length > b_length) -
           (a_length < b_length);
}

static const ueec_export_record16 *find_record(
    const ueec_export_record16 *records,
    size_t count,
    const uint8_t *name,
    size_t name_length
)
{
    size_t first = 0;
    size_t last = count;

    while (first < last) {

        size_t middle =
            first + (last - first) / 2;

        const ueec_export_record16 *record =
            &records[middle];

        int comparison = compare_names(
            name, name_length,
            record->name, record->name_length
        );

        if (comparison == 0)
            return record;

        if (comparison < 0)
            last = middle;
        else
            first = middle + 1;
    }

    return NULL;
}

ueec_lookup_status ueec_export_lookup_name(
    const ueec_package_view *package,
    const uint8_t *name,
    size_t name_length,
    ueec_symbol_location *result
)
{
    if (!package || !result ||
        package->section_count == 0 ||
        package->section_count >
            UEEC_MAX_PACKAGE_SECTIONS)
        return UEEC_LOOKUP_INVALID_ARGUMENT;

    if (!name ||
        name_length == 0 ||
        name_length > UINT16_MAX ||
        memchr(name, 0, name_length))
        return UEEC_LOOKUP_INVALID_NAME;

    bool found = false;

    ueec_symbol_location location = {0};

    for (size_t i = 1;
         i < package->section_count;
         ++i) {

        const ueec_reader_section *section =
            &package->sections[i];

        if (section->header.type != UEEC_SECTION_EXPORT)
            continue;

        size_t size =
            (size_t)section->header.data_size;

        if (!section->payload ||
            (uint64_t)size != section->header.data_size)
            return UEEC_LOOKUP_INVALID_METADATA;

        size_t count = 0;

        ueec_meta_status status =
            ueec_export_flat16_measure(
                section->payload,
                size,
                package->endian,
                &count
            );

        if (status == UEEC_META_OUT_OF_MEMORY)
            return UEEC_LOOKUP_OUT_OF_MEMORY;

        if (status != UEEC_META_OK ||
            count > SIZE_MAX / sizeof(ueec_export_record16))
            return UEEC_LOOKUP_INVALID_METADATA;

        if (count == 0)
            continue;

        ueec_export_record16 *records =
            malloc(count * sizeof(*records));

        if (!records)
            return UEEC_LOOKUP_OUT_OF_MEMORY;

        size_t written = 0;

        status = ueec_export_flat16_decode(
            section->payload,
            size,
            package->endian,
            records,
            count,
            &written
        );

        if (status != UEEC_META_OK ||
            written != count) {

            free(records);

            return status == UEEC_META_OUT_OF_MEMORY
                ? UEEC_LOOKUP_OUT_OF_MEMORY
                : UEEC_LOOKUP_INVALID_METADATA;
        }

        const ueec_export_record16 *record =
            find_record(
                records, count,
                name, name_length
            );

        if (record) {

            if (found) {
                free(records);
                return UEEC_LOOKUP_AMBIGUOUS;
            }

            size_t local = record->section;

            if (local == 0 ||
                local >= package->section_count ||
                record->offset >=
                    package->sections[local].header.data_size) {

                free(records);
                return UEEC_LOOKUP_INVALID_METADATA;
            }

            location = (ueec_symbol_location) {
                .local_section = (uint16_t)local,
                .global_section =
                    package->global_sections[local],
                .offset = record->offset,
                .section_type =
                    package->sections[local].header.type
            };

            found = true;
        }

        free(records);
    }

    if (!found)
        return UEEC_LOOKUP_NOT_FOUND;

    *result = location;

    return UEEC_LOOKUP_OK;
}

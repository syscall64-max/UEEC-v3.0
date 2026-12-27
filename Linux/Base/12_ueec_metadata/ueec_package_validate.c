#include "ueec_package_validate.h"

#include <stdlib.h>
#include <string.h>

static bool add_count(
    size_t *total,
    size_t amount
)
{
    if (amount > SIZE_MAX - *total)
        return false;

    *total += amount;

    return true;
}

static void *allocate_array(
    size_t count,
    size_t width,
    ueec_meta_status *status
)
{
    if (*status != UEEC_META_OK || count == 0)
        return NULL;

    if (count > SIZE_MAX / width) {

        *status = UEEC_META_OVERFLOW;
        return NULL;
    }

    void *result = malloc(count * width);

    if (!result)
        *status = UEEC_META_OUT_OF_MEMORY;

    return result;
}

static int compare_export_names(
    const void *left,
    const void *right
)
{
    const ueec_export_record16 *a = left;
    const ueec_export_record16 *b = right;

    size_t minimum =
        a->name_length < b->name_length
        ? a->name_length : b->name_length;

    int comparison = memcmp(
        a->name, b->name, minimum
    );

    if (comparison != 0)
        return comparison;

    return (a->name_length > b->name_length) -
           (a->name_length < b->name_length);
}

static bool metadata_type(uint16_t type)
{
    return type == UEEC_SECTION_RELOCATION ||
           type == UEEC_SECTION_EXPORT ||
           type == UEEC_SECTION_IMPORT;
}

static ueec_meta_status measure_package(
    const ueec_package_view *package,
    ueec_package_validation_summary *summary
)
{
    for (size_t i = 1;
         i < package->section_count;
         ++i) {

        const ueec_reader_section *s =
            &package->sections[i];

        if (!metadata_type(s->header.type))
            continue;

        size_t size = (size_t)s->header.data_size;

        if ((uint64_t)size != s->header.data_size)
            return UEEC_META_OVERFLOW;

        if (s->storage.kind != UEEC_STORAGE_FILE ||
            !s->payload ||
            s->storage.file_data_size < size)
            return UEEC_META_TRUNCATED;

        ueec_meta_status status;
        size_t count;

        switch (s->header.type) {

        case UEEC_SECTION_RELOCATION:

            status = ueec_flat16_measure(
                s->payload, size,
                package->endian, &count
            );

            if (status != UEEC_META_OK)
                return status;

            ++summary->relocation_sections;

            if (!add_count(
                    &summary->relocation_records,
                    count
                ))
                return UEEC_META_OVERFLOW;

            break;

        case UEEC_SECTION_EXPORT:

            status = ueec_export_flat16_measure(
                s->payload, size,
                package->endian, &count
            );

            if (status != UEEC_META_OK)
                return status;

            ++summary->export_sections;

            if (!add_count(
                    &summary->export_records,
                    count
                ))
                return UEEC_META_OVERFLOW;

            break;

        case UEEC_SECTION_IMPORT: {

            ueec_import16_counts counts;

            status = ueec_import16_measure(
                s->payload, size,
                package->endian, &counts
            );

            if (status != UEEC_META_OK)
                return status;

            ++summary->import_sections;

            if (!add_count(
                    &summary->import_libraries,
                    counts.library_count
                ) ||
                !add_count(
                    &summary->import_records,
                    counts.record_count
                ))
                return UEEC_META_OVERFLOW;

            break;
        }

        default:
            break;
        }
    }

    return UEEC_META_OK;
}

ueec_meta_status ueec_validate_package_metadata(
    const ueec_package_view *package,
    ueec_package_validation_summary *result
)
{
    if (!result)
        return UEEC_META_INVALID_ARGUMENT;

    ueec_meta_status status =
        ueec_validate_x86_64_profile(package);

    if (status != UEEC_META_OK)
        return status;

    ueec_package_validation_summary summary = {0};

    status = measure_package(
        package, &summary
    );

    if (status != UEEC_META_OK)
        return status;

    size_t patch_count = summary.relocation_records;

    if (!add_count(
            &patch_count,
            summary.import_records
        ))
        return UEEC_META_OVERFLOW;

    ueec_flat16_record *relocations =
        allocate_array(
            summary.relocation_records,
            sizeof(*relocations),
            &status
        );

    ueec_export_record16 *exports =
        allocate_array(
            summary.export_records,
            sizeof(*exports),
            &status
        );

    ueec_import_library16 *libraries =
        allocate_array(
            summary.import_libraries,
            sizeof(*libraries),
            &status
        );

    ueec_import_record16 *imports =
        allocate_array(
            summary.import_records,
            sizeof(*imports),
            &status
        );

    ueec_patch_span *spans =
        allocate_array(
            patch_count,
            sizeof(*spans),
            &status
        );

    if (status != UEEC_META_OK)
        goto cleanup;

    size_t r = 0;
    size_t e = 0;
    size_t l = 0;
    size_t m = 0;
    size_t p = 0;

    for (size_t i = 1;
         i < package->section_count;
         ++i) {

        const ueec_reader_section *s =
            &package->sections[i];

        if (!metadata_type(s->header.type))
            continue;

        size_t size = (size_t)s->header.data_size;

        size_t count;

        switch (s->header.type) {

        case UEEC_SECTION_RELOCATION:

            status = ueec_flat16_decode(
                s->payload, size,
                package->endian,
                relocations + r,
                summary.relocation_records - r,
                &count
            );

            if (status != UEEC_META_OK)
                goto cleanup;

            for (size_t j = 0; j < count; ++j) {

                status = ueec_validate_abs64_reference(
                    package,
                    &relocations[r + j],
                    &spans[p]
                );

                if (status != UEEC_META_OK)
                    goto cleanup;

                ++p;
            }

            r += count;

            break;

        case UEEC_SECTION_EXPORT:

            status = ueec_export_flat16_decode(
                s->payload, size,
                package->endian,
                exports + e,
                summary.export_records - e,
                &count
            );

            if (status != UEEC_META_OK)
                goto cleanup;

            for (size_t j = 0; j < count; ++j) {

                status =
                    ueec_validate_export_reference(
                        package,
                        &exports[e + j]
                    );

                if (status != UEEC_META_OK)
                    goto cleanup;
            }

            e += count;

            break;

        case UEEC_SECTION_IMPORT: {

            ueec_import16_counts counts;

            status = ueec_import16_decode(
                s->payload, size,
                package->endian,
                libraries + l,
                summary.import_libraries - l,
                imports + m,
                summary.import_records - m,
                &counts
            );

            if (status != UEEC_META_OK)
                goto cleanup;

            for (size_t j = 0;
                 j < counts.record_count;
                 ++j) {

                status =
                    ueec_validate_import_reference64(
                        package,
                        &imports[m + j],
                        &spans[p]
                    );

                if (status != UEEC_META_OK)
                    goto cleanup;

                ++p;
            }

            l += counts.library_count;
            m += counts.record_count;

            break;
        }

        default:
            break;
        }
    }

    if (r != summary.relocation_records ||
        e != summary.export_records ||
        l != summary.import_libraries ||
        m != summary.import_records ||
        p != patch_count) {

        status = UEEC_META_INVALID_COUNT;
        goto cleanup;
    }

    /*
     * Detect duplicate export names across
     * all EXPORT sections in this package.
     */

    if (summary.export_records > 1) {

        qsort(
            exports,
            summary.export_records,
            sizeof(*exports),
            compare_export_names
        );

        for (size_t i = 1;
             i < summary.export_records;
             ++i) {

            if (compare_export_names(
                    &exports[i - 1],
                    &exports[i]
                ) == 0) {

                status = UEEC_META_DUPLICATE_NAME;
                goto cleanup;
            }
        }
    }

    /*
     * Check overlaps across every relocation
     * and import destination in the package.
     */

    status = ueec_validate_patch_spans(
        spans, patch_count
    );

    if (status == UEEC_META_OK)
        *result = summary;

cleanup:
    free(spans);
    free(imports);
    free(libraries);
    free(exports);
    free(relocations);

    return status;
}

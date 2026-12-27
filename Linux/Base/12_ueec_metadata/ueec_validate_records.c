#include "ueec_validate_records.h"

#include <stdlib.h>

#define ABS64_TYPE 1u
#define X86_64_POINTER_SIZE 8u

static bool valid_package(
    const ueec_package_view *package
)
{
    return package &&
           package->section_count >= 1 &&
           package->section_count <=
               UEEC_MAX_PACKAGE_SECTIONS;
}

static bool valid_index(
    const ueec_package_view *package,
    size_t index
)
{
    return index >= 1 &&
           index <= 32 &&
           index < package->section_count;
}

static bool supported_resident_type(
    uint16_t type
)
{
    return type == UEEC_SECTION_CODE ||
           type == UEEC_SECTION_INIT_DATA ||
           type == UEEC_SECTION_CONSTANT_DATA ||
           type == UEEC_SECTION_UNINIT_DATA;
}

static bool within_section(
    uint64_t offset,
    uint64_t width,
    uint64_t size
)
{
    return offset <= size &&
           width <= size - offset;
}

static uint64_t read_le64(
    const uint8_t *data
)
{
    uint64_t value = 0;

    for (unsigned i = 0; i < 8; ++i)
        value |= (uint64_t)data[i] << (i * 8u);

    return value;
}

ueec_meta_status ueec_validate_x86_64_profile(
    const ueec_package_view *package
)
{
    if (!valid_package(package))
        return UEEC_META_INVALID_ARGUMENT;

    const ueec_package_hdr *p =
        &package->package;

    if (p->machine_type != 0 ||
        p->machine != 10 ||
        p->system_type != 2 ||
        p->system != 2 ||
        p->encode ||
        p->kernel_mode ||
        !p->user_mode)
        return UEEC_META_UNSUPPORTED_TARGET;

    return UEEC_META_OK;
}

ueec_meta_status ueec_validate_export_reference(
    const ueec_package_view *package,
    const ueec_export_record16 *record
)
{
    if (!valid_package(package) || !record)
        return UEEC_META_INVALID_ARGUMENT;

    if (!valid_index(package, record->section))
        return UEEC_META_INVALID_SECTION;

    const ueec_reader_section *section =
        &package->sections[record->section];

    if (!supported_resident_type(
            section->header.type
        ))
        return UEEC_META_INVALID_SECTION_TYPE;

    if (record->offset >= section->header.data_size)
        return UEEC_META_INVALID_OFFSET;

    return UEEC_META_OK;
}

ueec_meta_status ueec_validate_abs64_reference(
    const ueec_package_view *package,
    const ueec_flat16_record *record,
    ueec_patch_span *result
)
{
    if (!record || !result)
        return UEEC_META_INVALID_ARGUMENT;

    ueec_meta_status status =
        ueec_validate_x86_64_profile(package);

    if (status != UEEC_META_OK)
        return status;

    if (record->type != ABS64_TYPE)
        return UEEC_META_UNSUPPORTED_RELOCATION_TYPE;

    if (!valid_index(
            package, record->target_section
        ) ||
        !valid_index(
            package, record->source_section
        ))
        return UEEC_META_INVALID_SECTION;

    const ueec_reader_section *target =
        &package->sections[record->target_section];

    const ueec_reader_section *source =
        &package->sections[record->source_section];

    if (target->header.type !=
            UEEC_SECTION_INIT_DATA &&
        target->header.type !=
            UEEC_SECTION_CONSTANT_DATA)
        return UEEC_META_INVALID_SECTION_TYPE;

    if (!supported_resident_type(
            source->header.type
        ))
        return UEEC_META_INVALID_SECTION_TYPE;

    if (!within_section(
            record->offset,
            X86_64_POINTER_SIZE,
            target->header.data_size
        ))
        return UEEC_META_INVALID_OFFSET;

    if (target->storage.kind != UEEC_STORAGE_FILE ||
        !target->payload ||
        !within_section(
            record->offset,
            X86_64_POINTER_SIZE,
            target->storage.file_data_size
        ))
        return UEEC_META_INVALID_OFFSET;

    /*
     * The x86-64 target payload is little-endian,
     * independently of metadata byte order.
     */

    uint64_t value = read_le64(
        target->payload + record->offset
    );

    if (value >= source->header.data_size)
        return UEEC_META_INVALID_OFFSET;

    *result = (ueec_patch_span) {
        .global_section =
            package->global_sections[
                record->target_section
            ],
        .offset = record->offset,
        .width = X86_64_POINTER_SIZE
    };

    return UEEC_META_OK;
}

ueec_meta_status ueec_validate_import_reference64(
    const ueec_package_view *package,
    const ueec_import_record16 *record,
    ueec_patch_span *result
)
{
    if (!record || !result)
        return UEEC_META_INVALID_ARGUMENT;

    ueec_meta_status status =
        ueec_validate_x86_64_profile(package);

    if (status != UEEC_META_OK)
        return status;

    if (record->kind != UEEC_IMPORT_BY_NAME &&
        record->kind != UEEC_IMPORT_BY_ORDINAL)
        return UEEC_META_INVALID_IMPORT_KIND;

    if (!valid_index(package, record->section))
        return UEEC_META_INVALID_SECTION;

    const ueec_reader_section *target =
        &package->sections[record->section];

    if (target->header.type !=
            UEEC_SECTION_INIT_DATA &&
        target->header.type !=
            UEEC_SECTION_UNINIT_DATA)
        return UEEC_META_INVALID_SECTION_TYPE;

    if (record->offset % X86_64_POINTER_SIZE != 0)
        return UEEC_META_MISALIGNED_SLOT;

    if (!within_section(
            record->offset,
            X86_64_POINTER_SIZE,
            target->header.data_size
        ))
        return UEEC_META_INVALID_OFFSET;

    *result = (ueec_patch_span) {
        .global_section =
            package->global_sections[
                record->section
            ],
        .offset = record->offset,
        .width = X86_64_POINTER_SIZE
    };

    return UEEC_META_OK;
}

static int compare_spans(
    const void *left,
    const void *right
)
{
    const ueec_patch_span *a = left;
    const ueec_patch_span *b = right;

    if (a->global_section != b->global_section)
        return (a->global_section > b->global_section) -
               (a->global_section < b->global_section);

    return (a->offset > b->offset) -
           (a->offset < b->offset);
}

ueec_meta_status ueec_validate_patch_spans(
    ueec_patch_span *spans,
    size_t count
)
{
    if (count == 0)
        return UEEC_META_OK;

    if (!spans)
        return UEEC_META_INVALID_ARGUMENT;

    if (count > SIZE_MAX / sizeof(*spans))
        return UEEC_META_OVERFLOW;

    for (size_t i = 0; i < count; ++i) {

        if (spans[i].global_section == 0 ||
            spans[i].width == 0)
            return UEEC_META_INVALID_ARGUMENT;

        if (spans[i].width >
            UINT64_MAX - spans[i].offset)
            return UEEC_META_OVERFLOW;
    }

    qsort(
        spans, count,
        sizeof(*spans),
        compare_spans
    );

    for (size_t i = 1; i < count; ++i) {

        const ueec_patch_span *a =
            &spans[i - 1];

        const ueec_patch_span *b =
            &spans[i];

        if (a->global_section == b->global_section &&
            b->offset - a->offset < a->width)
            return UEEC_META_PATCH_OVERLAP;
    }

    return UEEC_META_OK;
}

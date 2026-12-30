#include "ueec_local_relocation.h"
#include "ueec_package_validate.h"

#include <stdlib.h>

static ueec_relocation_status from_metadata(
    ueec_meta_status status
)
{
    if (status == UEEC_META_OK)
        return UEEC_RELOCATION_OK;

    if (status == UEEC_META_OUT_OF_MEMORY)
        return UEEC_RELOCATION_OUT_OF_MEMORY;

    return UEEC_RELOCATION_INVALID_METADATA;
}

static ueec_relocation_status from_address(
    ueec_address_status status
)
{
    if (status == UEEC_ADDRESS_OK)
        return UEEC_RELOCATION_OK;

    if (status == UEEC_ADDRESS_MISSING)
        return UEEC_RELOCATION_MISSING_ADDRESS;

    if (status == UEEC_ADDRESS_OVERFLOW)
        return UEEC_RELOCATION_OVERFLOW;

    return UEEC_RELOCATION_INVALID_ADDRESS;
}

static ueec_relocation_status from_abs64(
    ueec_abs64_status status
)
{
    if (status == UEEC_ABS64_OK)
        return UEEC_RELOCATION_OK;

    if (status == UEEC_ABS64_OVERFLOW)
        return UEEC_RELOCATION_OVERFLOW;

    return UEEC_RELOCATION_INVALID_METADATA;
}

void ueec_local_relocation_destroy(
    ueec_local_relocation_plan *plan
)
{
    if (!plan)
        return;

    free(plan->patches);

    *plan = (ueec_local_relocation_plan){0};
}

static ueec_relocation_status build_patch(
    const ueec_address_map *map,
    const ueec_flat16_record *record,
    ueec_relocation_patch *result
)
{
    const ueec_package_view *package =
        map->package;

    ueec_patch_span span;

    ueec_relocation_status status =
        from_metadata(
            ueec_validate_abs64_reference(
                package, record, &span
            )
        );

    if (status != UEEC_RELOCATION_OK)
        return status;

    const ueec_reader_section *target =
        &package->sections[record->target_section];

    const ueec_reader_section *source =
        &package->sections[record->source_section];

    size_t target_size =
        (size_t)target->header.data_size;

    if ((uint64_t)target_size !=
            target->header.data_size)
        return UEEC_RELOCATION_OVERFLOW;

    uint64_t source_offset;

    status = from_abs64(
        ueec_abs64_read(
            target->payload,
            target_size,
            record->offset,
            &source_offset
        )
    );

    if (status != UEEC_RELOCATION_OK)
        return status;

    uint64_t source_address;
    uint64_t target_address;

    status = from_address(
        ueec_address_map_get(
            map,
            record->source_section,
            &source_address
        )
    );

    if (status != UEEC_RELOCATION_OK)
        return status;

    status = from_address(
        ueec_address_map_get(
            map,
            record->target_section,
            &target_address
        )
    );

    if (status != UEEC_RELOCATION_OK)
        return status;

    uint64_t destination_address;

    status = from_abs64(
        ueec_abs64_calculate(
            target_address,
            target->header.data_size,
            record->offset,
            &destination_address
        )
    );

    if (status != UEEC_RELOCATION_OK)
        return status;

    if (destination_address >
            UINT64_MAX - (UEEC_ABS64_WIDTH - 1))
        return UEEC_RELOCATION_OVERFLOW;

    uint64_t value;

    status = from_abs64(
        ueec_abs64_calculate(
            source_address,
            source->header.data_size,
            source_offset,
            &value
        )
    );

    if (status != UEEC_RELOCATION_OK)
        return status;

    *result = (ueec_relocation_patch) {
        .destination_local_section =
            record->target_section,
        .destination_global_section =
            span.global_section,
        .destination_offset = span.offset,
        .destination_address = destination_address,

        .source_local_section =
            record->source_section,
        .source_global_section =
            package->global_sections[
                record->source_section
            ],
        .source_offset = source_offset,

        .value = value
    };

    return UEEC_RELOCATION_OK;
}

static ueec_relocation_status append_section(
    const ueec_address_map *map,
    const ueec_reader_section *section,
    ueec_local_relocation_plan *plan,
    size_t capacity
)
{
    size_t size =
        (size_t)section->header.data_size;

    if (!section->payload ||
        (uint64_t)size != section->header.data_size)
        return UEEC_RELOCATION_INVALID_METADATA;

    size_t count;

    ueec_relocation_status status =
        from_metadata(
            ueec_flat16_measure(
                section->payload,
                size,
                map->package->endian,
                &count
            )
        );

    if (status != UEEC_RELOCATION_OK)
        return status;

    if (plan->count > capacity ||
        count > capacity - plan->count)
        return UEEC_RELOCATION_INVALID_METADATA;

    if (count == 0)
        return UEEC_RELOCATION_OK;

    if (count > SIZE_MAX / sizeof(ueec_flat16_record))
        return UEEC_RELOCATION_OVERFLOW;

    ueec_flat16_record *records =
        malloc(count * sizeof(*records));

    if (!records)
        return UEEC_RELOCATION_OUT_OF_MEMORY;

    size_t written;

    status = from_metadata(
        ueec_flat16_decode(
            section->payload,
            size,
            map->package->endian,
            records,
            count,
            &written
        )
    );

    if (status != UEEC_RELOCATION_OK)
        goto done;

    if (written != count) {

        status = UEEC_RELOCATION_INVALID_METADATA;

        goto done;
    }

    for (size_t i = 0; i < count; ++i) {

        status = build_patch(
            map,
            &records[i],
            &plan->patches[plan->count]
        );

        if (status != UEEC_RELOCATION_OK)
            goto done;

        ++plan->count;
    }

done:

    free(records);

    return status;
}

ueec_relocation_status ueec_local_relocation_build(
    const ueec_address_map *map,
    ueec_local_relocation_plan *result
)
{
    if (!map || !map->package || !result ||
        result->package ||
        result->count ||
        result->patches)
        return UEEC_RELOCATION_INVALID_ARGUMENT;

    const ueec_package_view *package =
        map->package;

    ueec_package_validation_summary summary;

    ueec_relocation_status status =
        from_metadata(
            ueec_validate_package_metadata(
                package, &summary
            )
        );

    if (status != UEEC_RELOCATION_OK)
        return status;

    size_t capacity = summary.relocation_records;

    if (capacity >
            SIZE_MAX / sizeof(ueec_relocation_patch))
        return UEEC_RELOCATION_OVERFLOW;

    ueec_local_relocation_plan plan = {
        .package = package
    };

    if (capacity != 0) {

        plan.patches =
            malloc(capacity * sizeof(*plan.patches));

        if (!plan.patches)
            return UEEC_RELOCATION_OUT_OF_MEMORY;
    }

    for (size_t i = 1;
         i < package->section_count;
         ++i) {

        const ueec_reader_section *section =
            &package->sections[i];

        if (section->header.type !=
                UEEC_SECTION_RELOCATION)
            continue;

        status = append_section(
            map, section, &plan, capacity
        );

        if (status != UEEC_RELOCATION_OK)
            goto failed;
    }

    if (plan.count != capacity) {

        status = UEEC_RELOCATION_INVALID_METADATA;

        goto failed;
    }

    *result = plan;

    return UEEC_RELOCATION_OK;

failed:

    ueec_local_relocation_destroy(&plan);

    return status;
}

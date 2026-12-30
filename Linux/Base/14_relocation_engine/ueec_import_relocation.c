#include "ueec_import_relocation.h"
#include "ueec_validate_records.h"

#include <stdlib.h>

static ueec_relocation_status from_address(
    ueec_address_status status
)
{
    switch (status) {

    case UEEC_ADDRESS_OK:
        return UEEC_RELOCATION_OK;

    case UEEC_ADDRESS_MISSING:
        return UEEC_RELOCATION_MISSING_ADDRESS;

    case UEEC_ADDRESS_OVERFLOW:
        return UEEC_RELOCATION_OVERFLOW;

    default:
        return UEEC_RELOCATION_INVALID_ADDRESS;
    }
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

static ueec_relocation_status validate_map(
    const ueec_registry *registry,
    const ueec_address_map *maps,
    ueec_registry_id id
)
{
    if (id > registry->count)
        return UEEC_RELOCATION_INVALID_METADATA;

    const ueec_address_map *map = &maps[id];

    if (!map->package)
        return UEEC_RELOCATION_MISSING_ADDRESS;

    if (id != UEEC_DEPENDENCY_ROOT) {

        const ueec_package_view *expected;

        if (ueec_registry_get(
                registry, id, &expected
            ) != UEEC_REGISTRY_OK ||
            expected != map->package)
            return UEEC_RELOCATION_INVALID_ADDRESS;
    }

    if (ueec_validate_x86_64_profile(
            map->package
        ) != UEEC_META_OK)
        return UEEC_RELOCATION_INVALID_METADATA;

    return UEEC_RELOCATION_OK;
}

static ueec_relocation_status build_patch(
    const ueec_registry *registry,
    const ueec_address_map *maps,
    const ueec_symbol_binding *binding,
    ueec_import_patch *result
)
{
    if (binding->provider_id == UEEC_DEPENDENCY_ROOT)
        return UEEC_RELOCATION_INVALID_METADATA;

    ueec_relocation_status status =
        validate_map(
            registry, maps, binding->consumer_id
        );

    if (status != UEEC_RELOCATION_OK)
        return status;

    status = validate_map(
        registry, maps, binding->provider_id
    );

    if (status != UEEC_RELOCATION_OK)
        return status;

    const ueec_address_map *consumer =
        &maps[binding->consumer_id];

    const ueec_address_map *provider =
        &maps[binding->provider_id];

    const ueec_package_view *target =
        consumer->package;

    const ueec_package_view *source =
        provider->package;

    if (binding->destination_offset > UINT16_MAX ||
        binding->symbol.local_section > UINT8_MAX ||
        binding->symbol.offset > UINT16_MAX)
        return UEEC_RELOCATION_INVALID_METADATA;

    ueec_import_record16 import = {
        .kind = UEEC_IMPORT_BY_NAME,
        .section = binding->destination_local_section,
        .offset = (uint16_t)binding->destination_offset
    };

    ueec_patch_span span;

    if (ueec_validate_import_reference64(
            target, &import, &span
        ) != UEEC_META_OK)
        return UEEC_RELOCATION_INVALID_METADATA;

    if (span.global_section == 0 ||
        span.global_section !=
            binding->destination_global_section)
        return UEEC_RELOCATION_INVALID_METADATA;

    ueec_export_record16 export = {
        .section =
            (uint8_t)binding->symbol.local_section,
        .offset =
            (uint16_t)binding->symbol.offset
    };

    if (ueec_validate_export_reference(
            source, &export
        ) != UEEC_META_OK)
        return UEEC_RELOCATION_INVALID_METADATA;

    uint16_t local =
        binding->symbol.local_section;

    const ueec_reader_section *source_section =
        &source->sections[local];

    if (source->global_sections[local] == 0 ||
        source->global_sections[local] !=
            binding->symbol.global_section ||
        source_section->header.type !=
            binding->symbol.section_type)
        return UEEC_RELOCATION_INVALID_METADATA;

    uint64_t target_base;
    uint64_t source_base;

    status = from_address(
        ueec_address_map_get(
            consumer,
            binding->destination_local_section,
            &target_base
        )
    );

    if (status != UEEC_RELOCATION_OK)
        return status;

    status = from_address(
        ueec_address_map_get(
            provider, local, &source_base
        )
    );

    if (status != UEEC_RELOCATION_OK)
        return status;

    const ueec_reader_section *target_section =
        &target->sections[
            binding->destination_local_section
        ];

    uint64_t destination;

    status = from_abs64(
        ueec_abs64_calculate(
            target_base,
            target_section->header.data_size,
            binding->destination_offset,
            &destination
        )
    );

    if (status != UEEC_RELOCATION_OK)
        return status;

    if (destination >
        UINT64_MAX - (UEEC_ABS64_WIDTH - 1u))
        return UEEC_RELOCATION_OVERFLOW;

    if (destination % UEEC_ABS64_WIDTH != 0)
        return UEEC_RELOCATION_INVALID_ADDRESS;

    uint64_t value;

    status = from_abs64(
        ueec_abs64_calculate(
            source_base,
            source_section->header.data_size,
            binding->symbol.offset,
            &value
        )
    );

    if (status != UEEC_RELOCATION_OK)
        return status;

    *result = (ueec_import_patch) {
        .consumer_id = binding->consumer_id,

        .destination_local_section =
            binding->destination_local_section,

        .destination_global_section =
            binding->destination_global_section,

        .destination_offset =
            binding->destination_offset,

        .destination_address = destination,

        .provider_id = binding->provider_id,
        .symbol = binding->symbol,
        .value = value
    };

    return UEEC_RELOCATION_OK;
}

void ueec_import_relocation_destroy(
    ueec_import_relocation_plan *plan
)
{
    if (!plan)
        return;

    free(plan->patches);

    *plan = (ueec_import_relocation_plan){0};
}

ueec_relocation_status ueec_import_relocation_build(
    const ueec_registry *registry,
    const ueec_binding_plan *bindings,
    const ueec_address_map *maps,
    size_t map_count,
    ueec_import_relocation_plan *result
)
{
    if (!registry || !bindings ||
        !maps || !result ||
        registry->count > UEEC_REGISTRY_CAPACITY ||
        map_count != registry->count + 1 ||
        result->count || result->patches ||
        (bindings->count && !bindings->bindings))
        return UEEC_RELOCATION_INVALID_ARGUMENT;

    ueec_relocation_status status =
        validate_map(
            registry,
            maps,
            UEEC_DEPENDENCY_ROOT
        );

    if (status != UEEC_RELOCATION_OK)
        return status;

    if (bindings->count >
        SIZE_MAX / sizeof(ueec_import_patch))
        return UEEC_RELOCATION_OVERFLOW;

    ueec_import_relocation_plan plan = {0};

    if (bindings->count != 0) {

        plan.patches =
            malloc(
                bindings->count *
                sizeof(*plan.patches)
            );

        if (!plan.patches)
            return UEEC_RELOCATION_OUT_OF_MEMORY;
    }

    for (size_t i = 0;
         i < bindings->count;
         ++i) {

        status = build_patch(
            registry,
            maps,
            &bindings->bindings[i],
            &plan.patches[i]
        );

        if (status != UEEC_RELOCATION_OK) {

            ueec_import_relocation_destroy(&plan);

            return status;
        }

        ++plan.count;
    }

    *result = plan;

    return UEEC_RELOCATION_OK;
}

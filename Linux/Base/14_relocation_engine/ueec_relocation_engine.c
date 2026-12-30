#include "ueec_relocation_engine.h"
#include "ueec_validate_records.h"

#include <stdlib.h>

typedef struct {
    uint64_t address;
    uint64_t size;
} address_range;

static int compare_ranges(
    const void *left,
    const void *right
)
{
    const address_range *a = left;
    const address_range *b = right;

    return (a->address > b->address) -
           (a->address < b->address);
}

static ueec_engine_status from_binding(
    ueec_binding_status status
)
{
    switch (status) {

    case UEEC_BINDING_OK:
        return UEEC_ENGINE_OK;

    case UEEC_BINDING_OUT_OF_MEMORY:
        return UEEC_ENGINE_OUT_OF_MEMORY;

    case UEEC_BINDING_OVERFLOW:
        return UEEC_ENGINE_OVERFLOW;

    default:
        return UEEC_ENGINE_BINDING_ERROR;
    }
}

static ueec_engine_status from_relocation(
    ueec_relocation_status status
)
{
    switch (status) {

    case UEEC_RELOCATION_OK:
        return UEEC_ENGINE_OK;

    case UEEC_RELOCATION_INVALID_ARGUMENT:
        return UEEC_ENGINE_INVALID_ARGUMENT;

    case UEEC_RELOCATION_INVALID_METADATA:
        return UEEC_ENGINE_INVALID_METADATA;

    case UEEC_RELOCATION_MISSING_ADDRESS:
        return UEEC_ENGINE_MISSING_ADDRESS;

    case UEEC_RELOCATION_INVALID_ADDRESS:
        return UEEC_ENGINE_INVALID_ADDRESS;

    case UEEC_RELOCATION_OVERFLOW:
        return UEEC_ENGINE_OVERFLOW;

    case UEEC_RELOCATION_OUT_OF_MEMORY:
        return UEEC_ENGINE_OUT_OF_MEMORY;
    }

    return UEEC_ENGINE_INVALID_METADATA;
}

static ueec_engine_status from_patch(
    ueec_patch_plan_status status
)
{
    switch (status) {

    case UEEC_PATCH_PLAN_OK:
        return UEEC_ENGINE_OK;

    case UEEC_PATCH_PLAN_CONFLICT:
        return UEEC_ENGINE_PATCH_CONFLICT;

    case UEEC_PATCH_PLAN_OVERFLOW:
        return UEEC_ENGINE_OVERFLOW;

    case UEEC_PATCH_PLAN_OUT_OF_MEMORY:
        return UEEC_ENGINE_OUT_OF_MEMORY;

    default:
        return UEEC_ENGINE_INVALID_METADATA;
    }
}

static ueec_registry_id module_id(
    const ueec_binding_plan *bindings,
    size_t index
)
{
    return index == 0
        ? UEEC_DEPENDENCY_ROOT
        : bindings->order.ids[index - 1];
}

static ueec_engine_status validate_address_space(
    const ueec_registry *registry,
    const ueec_package_view *root,
    const ueec_binding_plan *bindings,
    const ueec_address_map *maps
)
{
    if (bindings->order.count > registry->count)
        return UEEC_ENGINE_INVALID_METADATA;

    size_t modules = bindings->order.count + 1;

    if (modules >
        SIZE_MAX / UEEC_MAX_PACKAGE_SECTIONS)
        return UEEC_ENGINE_OVERFLOW;

    size_t capacity =
        modules * UEEC_MAX_PACKAGE_SECTIONS;

    if (capacity >
        SIZE_MAX / sizeof(address_range))
        return UEEC_ENGINE_OVERFLOW;

    address_range *ranges =
        malloc(capacity * sizeof(*ranges));

    if (!ranges)
        return UEEC_ENGINE_OUT_OF_MEMORY;

    size_t count = 0;

    ueec_engine_status status = UEEC_ENGINE_OK;

    bool seen[UEEC_DEPENDENCY_MAX_NODES] = {0};

    for (size_t i = 0; i < modules; ++i) {

        ueec_registry_id id =
            module_id(bindings, i);

        if (id > registry->count || seen[id]) {

            status = UEEC_ENGINE_INVALID_METADATA;

            goto done;
        }

        seen[id] = true;

        const ueec_package_view *package = root;

        if (id != UEEC_DEPENDENCY_ROOT &&
            ueec_registry_get(
                registry, id, &package
            ) != UEEC_REGISTRY_OK) {

            status = UEEC_ENGINE_INVALID_METADATA;

            goto done;
        }

        const ueec_address_map *map = &maps[id];

        if (map->package != package ||
            map->present[0]) {

            status = UEEC_ENGINE_INVALID_ADDRESS;

            goto done;
        }

        if (ueec_validate_x86_64_profile(
                package
            ) != UEEC_META_OK) {

            status = UEEC_ENGINE_INVALID_METADATA;

            goto done;
        }

        for (size_t j = 1;
             j < package->section_count;
             ++j) {

            if (!map->present[j])
                continue;

            uint64_t address;

            if (ueec_address_map_get(
                    map, (uint16_t)j, &address
                ) != UEEC_ADDRESS_OK) {

                status = UEEC_ENGINE_INVALID_ADDRESS;

                goto done;
            }

            const ueec_reader_section *section =
                &package->sections[j];

            uint64_t size =
                section->header.section_size;

            if (size == 0 ||
                section->header.data_size > size) {

                status = UEEC_ENGINE_INVALID_ADDRESS;

                goto done;
            }

            if (size - 1 > UINT64_MAX - address) {

                status = UEEC_ENGINE_OVERFLOW;

                goto done;
            }

            ranges[count++] = (address_range) {
                .address = address,
                .size = size
            };
        }
    }

    if (count > 1) {

        qsort(
            ranges, count,
            sizeof(*ranges), compare_ranges
        );

        for (size_t i = 1; i < count; ++i) {

            if (ranges[i].address -
                ranges[i - 1].address <
                    ranges[i - 1].size) {

                status = UEEC_ENGINE_ADDRESS_OVERLAP;

                goto done;
            }
        }
    }

done:

    free(ranges);

    return status;
}

ueec_engine_status ueec_relocation_prepare(
    const ueec_registry *registry,
    const ueec_package_view *root,
    const ueec_address_map *maps,
    size_t map_count,
    ueec_patch_plan *result
)
{
    if (!registry || !root || !maps || !result ||
        result->count || result->patches ||
        registry->count > UEEC_REGISTRY_CAPACITY ||
        map_count != registry->count + 1)
        return UEEC_ENGINE_INVALID_ARGUMENT;

    ueec_binding_plan bindings = {0};

    ueec_engine_status status =
        from_binding(
            ueec_binding_plan_build(
                registry, root, &bindings
            )
        );

    if (status != UEEC_ENGINE_OK)
        return status;

    ueec_local_relocation_plan *locals = NULL;

    ueec_local_plan_entry *entries = NULL;

    ueec_import_relocation_plan imports = {0};

    size_t modules = bindings.order.count + 1;

    status = validate_address_space(
        registry, root, &bindings, maps
    );

    if (status != UEEC_ENGINE_OK)
        goto done;

    locals = calloc(
        modules, sizeof(*locals)
    );

    entries = malloc(
        modules * sizeof(*entries)
    );

    if (!locals || !entries) {

        status = UEEC_ENGINE_OUT_OF_MEMORY;

        goto done;
    }

    for (size_t i = 0; i < modules; ++i) {

        ueec_registry_id id =
            module_id(&bindings, i);

        status = from_relocation(
            ueec_local_relocation_build(
                &maps[id], &locals[i]
            )
        );

        if (status != UEEC_ENGINE_OK)
            goto done;

        entries[i] = (ueec_local_plan_entry) {
            .id = id,
            .plan = &locals[i]
        };
    }

    status = from_relocation(
        ueec_import_relocation_build(
            registry,
            &bindings,
            maps,
            map_count,
            &imports
        )
    );

    if (status != UEEC_ENGINE_OK)
        goto done;

    status = from_patch(
        ueec_patch_plan_build(
            entries, modules, &imports, result
        )
    );

done:

    if (locals) {

        for (size_t i = 0; i < modules; ++i)
            ueec_local_relocation_destroy(&locals[i]);
    }

    free(locals);
    free(entries);

    ueec_import_relocation_destroy(&imports);
    ueec_binding_plan_destroy(&bindings);

    return status;
}

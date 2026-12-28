#include "ueec_binding_plan.h"

#include <stdlib.h>

static ueec_binding_status from_dependency(
    ueec_dependency_status status
)
{
    switch (status) {

    case UEEC_DEPENDENCY_OK:
        return UEEC_BINDING_OK;

    case UEEC_DEPENDENCY_MISSING_LIBRARY:
        return UEEC_BINDING_MISSING_LIBRARY;

    case UEEC_DEPENDENCY_CYCLE:
        return UEEC_BINDING_CYCLE;

    case UEEC_DEPENDENCY_OUT_OF_MEMORY:
        return UEEC_BINDING_OUT_OF_MEMORY;

    case UEEC_DEPENDENCY_INVALID_ARGUMENT:
        return UEEC_BINDING_INVALID_ARGUMENT;

    default:
        return UEEC_BINDING_INVALID_METADATA;
    }
}

static ueec_binding_status from_resolution(
    ueec_resolve_status status
)
{
    switch (status) {

    case UEEC_RESOLVE_OK:
        return UEEC_BINDING_OK;

    case UEEC_RESOLVE_LIBRARY_NOT_FOUND:
        return UEEC_BINDING_MISSING_LIBRARY;

    case UEEC_RESOLVE_SYMBOL_NOT_FOUND:
        return UEEC_BINDING_MISSING_SYMBOL;

    case UEEC_RESOLVE_UNSUPPORTED_ORDINAL:
        return UEEC_BINDING_UNSUPPORTED_ORDINAL;

    case UEEC_RESOLVE_AMBIGUOUS_SYMBOL:
        return UEEC_BINDING_AMBIGUOUS_SYMBOL;

    case UEEC_RESOLVE_OUT_OF_MEMORY:
        return UEEC_BINDING_OUT_OF_MEMORY;

    default:
        return UEEC_BINDING_INVALID_METADATA;
    }
}

void ueec_binding_plan_destroy(
    ueec_binding_plan *plan
)
{
    if (!plan)
        return;

    free(plan->bindings);

    *plan = (ueec_binding_plan){0};
}

static ueec_binding_status reserve(
    ueec_binding_plan *plan,
    size_t *capacity,
    size_t extra
)
{
    size_t maximum =
        SIZE_MAX / sizeof(*plan->bindings);

    if (plan->count > maximum ||
        extra > maximum - plan->count)
        return UEEC_BINDING_OVERFLOW;

    size_t required = plan->count + extra;

    if (required <= *capacity)
        return UEEC_BINDING_OK;

    size_t next = *capacity ? *capacity : 16;

    while (next < required) {

        if (next > maximum / 2) {
            next = required;
            break;
        }

        next *= 2;
    }

    if (next > maximum)
        next = required;

    ueec_symbol_binding *bindings =
        realloc(
            plan->bindings,
            next * sizeof(*bindings)
        );

    if (!bindings)
        return UEEC_BINDING_OUT_OF_MEMORY;

    plan->bindings = bindings;

    *capacity = next;

    return UEEC_BINDING_OK;
}

static ueec_binding_status append_section(
    const ueec_registry *registry,
    const ueec_package_view *package,
    ueec_registry_id consumer,
    const ueec_reader_section *section,
    ueec_binding_plan *plan,
    size_t *capacity
)
{
    size_t size =
        (size_t)section->header.data_size;

    if (!section->payload ||
        (uint64_t)size != section->header.data_size)
        return UEEC_BINDING_INVALID_METADATA;

    ueec_import16_counts counts;

    ueec_meta_status metadata =
        ueec_import16_measure(
            section->payload,
            size,
            package->endian,
            &counts
        );

    if (metadata != UEEC_META_OK)
        return metadata == UEEC_META_OUT_OF_MEMORY
            ? UEEC_BINDING_OUT_OF_MEMORY
            : UEEC_BINDING_INVALID_METADATA;

    if (counts.library_count == 0 ||
        counts.record_count == 0)
        return UEEC_BINDING_INVALID_METADATA;

    if (counts.library_count >
            SIZE_MAX / sizeof(ueec_import_library16) ||
        counts.record_count >
            SIZE_MAX / sizeof(ueec_import_record16))
        return UEEC_BINDING_OVERFLOW;

    ueec_import_library16 *libraries =
        malloc(
            counts.library_count * sizeof(*libraries)
        );

    ueec_import_record16 *records =
        malloc(
            counts.record_count * sizeof(*records)
        );

    ueec_binding_status status = UEEC_BINDING_OK;

    if (!libraries || !records) {

        status = UEEC_BINDING_OUT_OF_MEMORY;

        goto done;
    }

    ueec_import16_counts written;

    metadata = ueec_import16_decode(
        section->payload,
        size,
        package->endian,
        libraries, counts.library_count,
        records, counts.record_count,
        &written
    );

    if (metadata != UEEC_META_OK) {

        status = metadata == UEEC_META_OUT_OF_MEMORY
            ? UEEC_BINDING_OUT_OF_MEMORY
            : UEEC_BINDING_INVALID_METADATA;

        goto done;
    }

    if (written.library_count != counts.library_count ||
        written.record_count != counts.record_count) {

        status = UEEC_BINDING_INVALID_METADATA;

        goto done;
    }

    status = reserve(
        plan, capacity, written.record_count
    );

    if (status != UEEC_BINDING_OK)
        goto done;

    for (size_t i = 0;
         i < written.library_count;
         ++i) {

        const ueec_import_library16 *library =
            &libraries[i];

        for (size_t j = 0;
             j < library->record_count;
             ++j) {

            const ueec_import_record16 *record =
                &library->records[j];

            size_t destination = record->section;

            if (destination == 0 ||
                destination >= package->section_count) {

                status = UEEC_BINDING_INVALID_METADATA;

                goto done;
            }

            ueec_resolved_import resolved;

            status = from_resolution(
                ueec_resolve_import_symbol(
                    registry,
                    library->name,
                    library->name_length,
                    record,
                    &resolved
                )
            );

            if (status != UEEC_BINDING_OK)
                goto done;

            plan->bindings[plan->count++] =
                (ueec_symbol_binding) {
                    .consumer_id = consumer,
                    .destination_local_section =
                        (uint16_t)destination,
                    .destination_global_section =
                        package->global_sections[destination],
                    .destination_offset = record->offset,
                    .provider_id = resolved.library_id,
                    .symbol = resolved.symbol
                };
        }
    }

done:

    free(libraries);
    free(records);

    return status;
}

static ueec_binding_status append_package(
    const ueec_registry *registry,
    const ueec_package_view *package,
    ueec_registry_id consumer,
    ueec_binding_plan *plan,
    size_t *capacity
)
{
    for (size_t i = 1;
         i < package->section_count;
         ++i) {

        const ueec_reader_section *section =
            &package->sections[i];

        if (section->header.type != UEEC_SECTION_IMPORT)
            continue;

        ueec_binding_status status =
            append_section(
                registry,
                package,
                consumer,
                section,
                plan,
                capacity
            );

        if (status != UEEC_BINDING_OK)
            return status;
    }

    return UEEC_BINDING_OK;
}

ueec_binding_status ueec_binding_plan_build(
    const ueec_registry *registry,
    const ueec_package_view *root,
    ueec_binding_plan *result
)
{
    if (!registry || !root || !result ||
        result->bindings ||
        result->count ||
        result->order.count)
        return UEEC_BINDING_INVALID_ARGUMENT;

    ueec_binding_plan plan = {0};

    ueec_dependency_graph graph;

    ueec_binding_status status =
        from_dependency(
            ueec_dependency_build(
                registry,
                root,
                &graph,
                &plan.order
            )
        );

    if (status != UEEC_BINDING_OK)
        return status;

    size_t capacity = 0;

    for (size_t i = 0;
         i < plan.order.count;
         ++i) {

        ueec_registry_id consumer =
            plan.order.ids[i];

        const ueec_package_view *package;

        if (ueec_registry_get(
                registry,
                consumer,
                &package
            ) != UEEC_REGISTRY_OK) {

            status = UEEC_BINDING_INVALID_METADATA;

            goto failed;
        }

        status = append_package(
            registry,
            package,
            consumer,
            &plan,
            &capacity
        );

        if (status != UEEC_BINDING_OK)
            goto failed;
    }

    status = append_package(
        registry,
        root,
        UEEC_DEPENDENCY_ROOT,
        &plan,
        &capacity
    );

    if (status != UEEC_BINDING_OK)
        goto failed;

    *result = plan;

    return UEEC_BINDING_OK;

failed:

    ueec_binding_plan_destroy(&plan);

    return status;
}

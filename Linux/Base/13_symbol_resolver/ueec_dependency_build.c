#include "ueec_dependency_build.h"

#include <stdlib.h>

static ueec_dependency_status metadata_status(
    ueec_meta_status status
)
{
    if (status == UEEC_META_OK)
        return UEEC_DEPENDENCY_OK;

    if (status == UEEC_META_OUT_OF_MEMORY)
        return UEEC_DEPENDENCY_OUT_OF_MEMORY;

    return UEEC_DEPENDENCY_INVALID_METADATA;
}

static ueec_dependency_status collect_section(
    const ueec_registry *registry,
    const ueec_package_view *package,
    const ueec_reader_section *section,
    ueec_registry_id consumer,
    ueec_dependency_graph *graph
)
{
    size_t size =
        (size_t)section->header.data_size;

    if (!section->payload ||
        (uint64_t)size != section->header.data_size)
        return UEEC_DEPENDENCY_INVALID_METADATA;

    ueec_import16_counts counts;

    ueec_meta_status status =
        ueec_import16_measure(
            section->payload,
            size,
            package->endian,
            &counts
        );

    if (status != UEEC_META_OK)
        return metadata_status(status);

    if (counts.library_count == 0 ||
        counts.record_count == 0 ||
        counts.library_count >
            SIZE_MAX / sizeof(ueec_import_library16) ||
        counts.record_count >
            SIZE_MAX / sizeof(ueec_import_record16))
        return UEEC_DEPENDENCY_INVALID_METADATA;

    ueec_import_library16 *libraries =
        malloc(
            counts.library_count * sizeof(*libraries)
        );

    ueec_import_record16 *records =
        malloc(
            counts.record_count * sizeof(*records)
        );

    if (!libraries || !records) {

        free(libraries);
        free(records);

        return UEEC_DEPENDENCY_OUT_OF_MEMORY;
    }

    ueec_import16_counts written;

    status = ueec_import16_decode(
        section->payload,
        size,
        package->endian,
        libraries, counts.library_count,
        records, counts.record_count,
        &written
    );

    ueec_dependency_status result =
        metadata_status(status);

    if (result == UEEC_DEPENDENCY_OK &&
        (written.library_count != counts.library_count ||
         written.record_count != counts.record_count))
        result = UEEC_DEPENDENCY_INVALID_METADATA;

    if (result == UEEC_DEPENDENCY_OK) {

        for (size_t i = 0;
             i < written.library_count;
             ++i) {

            ueec_registry_id provider;

            ueec_registry_status lookup =
                ueec_registry_find(
                    registry,
                    libraries[i].name,
                    libraries[i].name_length,
                    &provider
                );

            if (lookup == UEEC_REGISTRY_NOT_FOUND) {

                result =
                    UEEC_DEPENDENCY_MISSING_LIBRARY;

                break;
            }

            if (lookup != UEEC_REGISTRY_OK) {

                result =
                    UEEC_DEPENDENCY_INVALID_METADATA;

                break;
            }

            result = ueec_dependency_graph_add(
                graph, consumer, provider
            );

            if (result != UEEC_DEPENDENCY_OK)
                break;
        }
    }

    free(libraries);
    free(records);

    return result;
}

static ueec_dependency_status collect_package(
    const ueec_registry *registry,
    const ueec_package_view *package,
    ueec_registry_id consumer,
    ueec_dependency_graph *graph
)
{
    ueec_package_validation_summary summary;

    ueec_meta_status validation =
        ueec_validate_package_metadata(
            package, &summary
        );

    if (validation != UEEC_META_OK)
        return metadata_status(validation);

    for (size_t i = 1;
         i < package->section_count;
         ++i) {

        const ueec_reader_section *section =
            &package->sections[i];

        if (section->header.type != UEEC_SECTION_IMPORT)
            continue;

        ueec_dependency_status status =
            collect_section(
                registry,
                package,
                section,
                consumer,
                graph
            );

        if (status != UEEC_DEPENDENCY_OK)
            return status;
    }

    return UEEC_DEPENDENCY_OK;
}

ueec_dependency_status ueec_dependency_build(
    const ueec_registry *registry,
    const ueec_package_view *root,
    ueec_dependency_graph *result_graph,
    ueec_dependency_order *result_order
)
{
    if (!registry || !root ||
        !result_graph || !result_order ||
        registry->count > UEEC_REGISTRY_CAPACITY)
        return UEEC_DEPENDENCY_INVALID_ARGUMENT;

    ueec_dependency_graph graph;

    ueec_dependency_status status =
        ueec_dependency_graph_init(
            &graph, registry->count
        );

    if (status != UEEC_DEPENDENCY_OK)
        return status;

    ueec_registry_id pending[
        UEEC_DEPENDENCY_MAX_NODES
    ];

    bool seen[
        UEEC_DEPENDENCY_MAX_NODES
    ] = {0};

    size_t first = 0;
    size_t last = 1;

    pending[0] = UEEC_DEPENDENCY_ROOT;
    seen[0] = true;

    while (first < last) {

        ueec_registry_id consumer =
            pending[first++];

        const ueec_package_view *package = root;

        if (consumer != UEEC_DEPENDENCY_ROOT) {

            if (ueec_registry_get(
                    registry,
                    consumer,
                    &package
                ) != UEEC_REGISTRY_OK)
                return UEEC_DEPENDENCY_INVALID_METADATA;
        }

        status = collect_package(
            registry,
            package,
            consumer,
            &graph
        );

        if (status != UEEC_DEPENDENCY_OK)
            return status;

        for (size_t i = 1;
             i <= registry->count;
             ++i) {

            if (graph.edges[consumer][i] &&
                !seen[i]) {

                seen[i] = true;

                pending[last++] =
                    (ueec_registry_id)i;
            }
        }
    }

    ueec_dependency_order order;

    status = ueec_dependency_sort(
        &graph, &order
    );

    if (status != UEEC_DEPENDENCY_OK)
        return status;

    *result_graph = graph;
    *result_order = order;

    return UEEC_DEPENDENCY_OK;
}

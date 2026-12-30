#include "ueec_link_binding.h"

#include <stdlib.h>

static ueec_link_binding_status from_wire(
    ueec_wire_status status
)
{
    switch (status) {

    case UEEC_WIRE_OK:
        return UEEC_LINK_BINDING_OK;

    case UEEC_WIRE_OUT_OF_MEMORY:
        return UEEC_LINK_BINDING_OUT_OF_MEMORY;

    default:
        return UEEC_LINK_BINDING_INVALID_CONTAINER;
    }
}

static ueec_link_binding_status from_registry(
    ueec_registry_status status
)
{
    switch (status) {

    case UEEC_REGISTRY_OK:
        return UEEC_LINK_BINDING_OK;

    case UEEC_REGISTRY_FULL:
        return UEEC_LINK_BINDING_REGISTRY_FULL;

    case UEEC_REGISTRY_DUPLICATE_NAME:
        return UEEC_LINK_BINDING_DUPLICATE_LIBRARY;

    default:
        return UEEC_LINK_BINDING_INVALID_METADATA;
    }
}

static ueec_link_binding_status from_binding(
    ueec_binding_status status
)
{
    switch (status) {

    case UEEC_BINDING_OK:
        return UEEC_LINK_BINDING_OK;

    case UEEC_BINDING_MISSING_LIBRARY:
        return UEEC_LINK_BINDING_MISSING_LIBRARY;

    case UEEC_BINDING_MISSING_SYMBOL:
        return UEEC_LINK_BINDING_MISSING_SYMBOL;

    case UEEC_BINDING_CYCLE:
        return UEEC_LINK_BINDING_CYCLE;

    case UEEC_BINDING_UNSUPPORTED_ORDINAL:
        return UEEC_LINK_BINDING_UNSUPPORTED_ORDINAL;

    case UEEC_BINDING_AMBIGUOUS_SYMBOL:
        return UEEC_LINK_BINDING_AMBIGUOUS_SYMBOL;

    case UEEC_BINDING_OVERFLOW:
        return UEEC_LINK_BINDING_OVERFLOW;

    case UEEC_BINDING_OUT_OF_MEMORY:
        return UEEC_LINK_BINDING_OUT_OF_MEMORY;

    default:
        return UEEC_LINK_BINDING_INVALID_METADATA;
    }
}

void ueec_link_binding_destroy(
    ueec_link_binding *binding
)
{
    if (!binding)
        return;

    ueec_binding_plan_destroy(
        &binding->bindings
    );

    *binding = (ueec_link_binding){0};
}

ueec_link_binding_status ueec_link_binding_build(
    const uint8_t *data,
    size_t size,
    uint16_t root_package_index,
    ueec_link_binding *result
)
{
    if (!data || !result ||
        result->built ||
        result->root_package_index ||
        result->library_count ||
        result->bindings.bindings ||
        result->bindings.count ||
        result->bindings.order.count)
        return UEEC_LINK_BINDING_INVALID_ARGUMENT;

    ueec_reader_view container;

    ueec_link_binding_status status =
        from_wire(
            ueec_read_container(
                data, size, &container
            )
        );

    if (status != UEEC_LINK_BINDING_OK)
        return status;

    size_t package_count =
        container.metadata.header.packages;

    if (root_package_index >= package_count)
        return UEEC_LINK_BINDING_INVALID_ROOT;

    ueec_package_view root;

    status = from_wire(
        ueec_meta_read_package(
            &container,
            root_package_index,
            &root
        )
    );

    if (status != UEEC_LINK_BINDING_OK)
        return status;

    if (!root.package.program)
        return UEEC_LINK_BINDING_INVALID_ROOT;

    ueec_package_validation_summary summary;

    ueec_meta_status validation =
        ueec_validate_package_metadata(
            &root, &summary
        );

    if (validation != UEEC_META_OK)
        return validation == UEEC_META_OUT_OF_MEMORY
            ? UEEC_LINK_BINDING_OUT_OF_MEMORY
            : UEEC_LINK_BINDING_INVALID_METADATA;

    size_t capacity = package_count - 1;

    if (capacity > UEEC_REGISTRY_CAPACITY)
        capacity = UEEC_REGISTRY_CAPACITY;

    ueec_package_view *libraries = NULL;

    if (capacity != 0) {

        libraries = calloc(
            capacity, sizeof(*libraries)
        );

        if (!libraries)
            return UEEC_LINK_BINDING_OUT_OF_MEMORY;
    }

    ueec_registry registry = {0};

    ueec_link_binding binding = {
        .root_package_index = root_package_index
    };

    for (size_t i = 0; i < package_count; ++i) {

        if (i == root_package_index)
            continue;

        ueec_package_view package;

        status = from_wire(
            ueec_meta_read_package(
                &container,
                (uint16_t)i,
                &package
            )
        );

        if (status != UEEC_LINK_BINDING_OK)
            goto done;

        /*
         * Other program packages are independent.
         * Only library packages enter the registry.
         */

        if (!package.package.library)
            continue;

        if (registry.count >= capacity) {

            status = UEEC_LINK_BINDING_REGISTRY_FULL;

            goto done;
        }

        size_t index = registry.count;

        libraries[index] = package;

        ueec_registry_id id;

        status = from_registry(
            ueec_registry_add(
                &registry,
                package.name.data,
                package.name.length,
                &libraries[index],
                &id
            )
        );

        if (status != UEEC_LINK_BINDING_OK)
            goto done;

        if (id != index + 1u) {

            status = UEEC_LINK_BINDING_INVALID_METADATA;

            goto done;
        }

        binding.library_packages[index] =
            (uint16_t)i;
    }

    binding.library_count = registry.count;

    status = from_binding(
        ueec_binding_plan_build(
            &registry,
            &root,
            &binding.bindings
        )
    );

    if (status != UEEC_LINK_BINDING_OK)
        goto done;

    binding.built = true;

    *result = binding;

    binding = (ueec_link_binding){0};

done:

    ueec_link_binding_destroy(&binding);

    free(libraries);

    return status;
}

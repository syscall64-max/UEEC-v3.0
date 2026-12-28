#include "ueec_registry.h"

#include <string.h>

static bool valid_name(
    const uint8_t *name,
    size_t length
)
{
    return name &&
           length > 0 &&
           length <= UINT16_MAX &&
           memchr(name, 0, length) == NULL;
}

ueec_registry_status ueec_registry_find(
    const ueec_registry *registry,
    const uint8_t *name,
    size_t name_length,
    ueec_registry_id *result
)
{
    if (!registry || !result ||
        registry->count > UEEC_REGISTRY_CAPACITY)
        return UEEC_REGISTRY_INVALID_ARGUMENT;

    if (!valid_name(name, name_length))
        return UEEC_REGISTRY_INVALID_NAME;

    for (size_t i = 0; i < registry->count; ++i) {

        const ueec_registry_entry *entry =
            &registry->entries[i];

        if (entry->name.length == name_length &&
            memcmp(
                entry->name.data,
                name,
                name_length
            ) == 0) {

            *result = (ueec_registry_id)(i + 1);

            return UEEC_REGISTRY_OK;
        }
    }

    return UEEC_REGISTRY_NOT_FOUND;
}

ueec_registry_status ueec_registry_add(
    ueec_registry *registry,
    const uint8_t *name,
    size_t name_length,
    const ueec_package_view *package,
    ueec_registry_id *result
)
{
    if (!registry || !package || !result ||
        registry->count > UEEC_REGISTRY_CAPACITY)
        return UEEC_REGISTRY_INVALID_ARGUMENT;

    if (!valid_name(name, name_length))
        return UEEC_REGISTRY_INVALID_NAME;

    ueec_registry_id existing;

    ueec_registry_status status =
        ueec_registry_find(
            registry,
            name,
            name_length,
            &existing
        );

    if (status == UEEC_REGISTRY_OK)
        return UEEC_REGISTRY_DUPLICATE_NAME;

    if (status != UEEC_REGISTRY_NOT_FOUND)
        return status;

    if (registry->count == UEEC_REGISTRY_CAPACITY)
        return UEEC_REGISTRY_FULL;

    if (!package->package.library)
        return UEEC_REGISTRY_NOT_LIBRARY;

    ueec_package_validation_summary summary;

    if (ueec_validate_package_metadata(
            package, &summary
        ) != UEEC_META_OK)
        return UEEC_REGISTRY_INVALID_METADATA;

    size_t index = registry->count;

    registry->entries[index] =
        (ueec_registry_entry) {
            .name = {
                .data = name,
                .length = name_length
            },
            .package = package
        };

    registry->count++;

    *result = (ueec_registry_id)(index + 1);

    return UEEC_REGISTRY_OK;
}

ueec_registry_status ueec_registry_get(
    const ueec_registry *registry,
    ueec_registry_id id,
    const ueec_package_view **result
)
{
    if (!registry || !result ||
        registry->count > UEEC_REGISTRY_CAPACITY)
        return UEEC_REGISTRY_INVALID_ARGUMENT;

    if (id == 0 || id > registry->count)
        return UEEC_REGISTRY_NOT_FOUND;

    *result = registry->entries[id - 1].package;

    return UEEC_REGISTRY_OK;
}

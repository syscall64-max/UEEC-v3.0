#include "ueec_address_map.h"
#include "ueec_validate_records.h"

static bool resident_type(uint16_t type)
{
    return type == UEEC_SECTION_CODE ||
           type == UEEC_SECTION_INIT_DATA ||
           type == UEEC_SECTION_UNINIT_DATA ||
           type == UEEC_SECTION_CONSTANT_DATA;
}

static ueec_address_status validate_index(
    const ueec_address_map *map,
    uint16_t local_section
)
{
    if (!map || !map->package)
        return UEEC_ADDRESS_INVALID_ARGUMENT;

    const ueec_package_view *package =
        map->package;

    if (package->section_count == 0 ||
        package->section_count >
            UEEC_MAX_PACKAGE_SECTIONS)
        return UEEC_ADDRESS_INVALID_PACKAGE;

    if (local_section == 0 ||
        local_section >= package->section_count)
        return UEEC_ADDRESS_INVALID_SECTION;

    if (!resident_type(
            package->sections[local_section].header.type
        ))
        return UEEC_ADDRESS_INVALID_SECTION_TYPE;

    return UEEC_ADDRESS_OK;
}

ueec_address_status ueec_address_map_init(
    ueec_address_map *map,
    const ueec_package_view *package
)
{
    if (!map || !package)
        return UEEC_ADDRESS_INVALID_ARGUMENT;

    if (package->section_count == 0 ||
        package->section_count >
            UEEC_MAX_PACKAGE_SECTIONS ||
        ueec_validate_x86_64_profile(package) !=
            UEEC_META_OK)
        return UEEC_ADDRESS_INVALID_PACKAGE;

    *map = (ueec_address_map) {
        .package = package
    };

    return UEEC_ADDRESS_OK;
}

ueec_address_status ueec_address_map_set(
    ueec_address_map *map,
    uint16_t local_section,
    uint64_t address
)
{
    ueec_address_status status =
        validate_index(map, local_section);

    if (status != UEEC_ADDRESS_OK)
        return status;

    const ueec_package_view *package =
        map->package;

    const ueec_reader_section *section =
        &package->sections[local_section];

    uint64_t size = section->header.section_size;

    if (size == 0 ||
        section->header.data_size > size)
        return UEEC_ADDRESS_INVALID_SIZE;

    if (size - 1 > UINT64_MAX - address)
        return UEEC_ADDRESS_OVERFLOW;

    if (map->present[local_section]) {

        return map->addresses[local_section] == address
            ? UEEC_ADDRESS_OK
            : UEEC_ADDRESS_CONFLICT;
    }

    uint64_t last = address + (size - 1);

    uint32_t global =
        package->global_sections[local_section];

    for (size_t i = 1;
         i < package->section_count;
         ++i) {

        if (!map->present[i])
            continue;

        uint64_t other_address =
            map->addresses[i];

        uint64_t other_size =
            package->sections[i].header.section_size;

        if (other_size == 0 ||
            other_size - 1 >
                UINT64_MAX - other_address)
            return UEEC_ADDRESS_INVALID_PACKAGE;

        uint64_t other_last =
            other_address + (other_size - 1);

        /*
         * Local aliases of the same global section
         * must describe the same numeric range.
         */

        if (package->global_sections[i] == global) {

            if (address != other_address ||
                size != other_size)
                return UEEC_ADDRESS_CONFLICT;

            continue;
        }

        /*
         * Distinct resident sections must not overlap
         * within this experimental address map.
         */

        if (address <= other_last &&
            other_address <= last)
            return UEEC_ADDRESS_OVERLAP;
    }

    map->addresses[local_section] = address;
    map->present[local_section] = true;

    return UEEC_ADDRESS_OK;
}

ueec_address_status ueec_address_map_get(
    const ueec_address_map *map,
    uint16_t local_section,
    uint64_t *result
)
{
    if (!result)
        return UEEC_ADDRESS_INVALID_ARGUMENT;

    ueec_address_status status =
        validate_index(map, local_section);

    if (status != UEEC_ADDRESS_OK)
        return status;

    if (!map->present[local_section])
        return UEEC_ADDRESS_MISSING;

    *result = map->addresses[local_section];

    return UEEC_ADDRESS_OK;
}

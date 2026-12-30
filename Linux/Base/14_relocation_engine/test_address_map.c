#include "ueec_address_map.h"
#include "ueec_package_validate.h"

#include <stdio.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-48s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static bool read_package(
    const char *path,
    uint8_t *data,
    size_t capacity,
    ueec_package_view *package
)
{
    FILE *file = fopen(path, "rb");

    if (!file)
        return false;

    size_t size = fread(data, 1, capacity, file);

    bool ok = fgetc(file) == EOF &&
              !ferror(file);

    fclose(file);

    ueec_reader_view container;
    ueec_package_validation_summary summary;

    return ok &&
           ueec_read_container(
               data, size, &container
           ) == UEEC_WIRE_OK &&
           ueec_meta_read_package(
               &container, 0, package
           ) == UEEC_WIRE_OK &&
           ueec_validate_package_metadata(
               package, &summary
           ) == UEEC_META_OK;
}

static bool init(
    ueec_address_map *map,
    const ueec_package_view *package
)
{
    return ueec_address_map_init(
        map, package
    ) == UEEC_ADDRESS_OK;
}

static bool set(
    ueec_address_map *map,
    uint16_t section,
    uint64_t address
)
{
    return ueec_address_map_set(
        map, section, address
    ) == UEEC_ADDRESS_OK;
}

static bool get(
    const ueec_address_map *map,
    uint16_t section,
    uint64_t expected
)
{
    uint64_t result;

    return ueec_address_map_get(
               map, section, &result
           ) == UEEC_ADDRESS_OK &&
           result == expected;
}

int main(void)
{
    uint8_t mixed_data[256];
    uint8_t bss_data[256];

    ueec_package_view mixed;
    ueec_package_view bss;

    if (!read_package(
            "../11_elf_to_ueec/mixed.ueec",
            mixed_data, sizeof(mixed_data), &mixed
        ) ||
        !read_package(
            "../11_elf_to_ueec/fixture_bss_abs64.ueec",
            bss_data, sizeof(bss_data), &bss
        )) {

        fprintf(stderr, "Fixture loading failed\n");
        return 1;
    }

    uint64_t code_size =
        mixed.sections[1].header.section_size;

    uint64_t constant_size =
        mixed.sections[2].header.section_size;

    if (code_size < 2 || constant_size == 0 ||
        bss.sections[3].header.type !=
            UEEC_SECTION_UNINIT_DATA) {

        fprintf(stderr, "Unexpected fixture layout\n");
        return 1;
    }

    ueec_address_map map;

    report("Initialize actual package address map",
        init(&map, &mixed)
    );

    uint64_t result = UINT64_MAX;

    report("Missing address preserves output",
        ueec_address_map_get(
            &map, 1, &result
        ) == UEEC_ADDRESS_MISSING &&
        result == UINT64_MAX
    );

    report("Assign numeric address zero",
        set(&map, 1, 0)
    );

    report("Numeric zero address remains present",
        get(&map, 1, 0)
    );

    report("Adjacent constant section accepted",
        set(&map, 2, code_size)
    );

    report("Adjacent initialized data accepted",
        set(
            &map, 3,
            code_size + constant_size
        )
    );

    report("Retrieve initialized data address",
        get(
            &map, 3,
            code_size + constant_size
        )
    );

    report("Repeated identical assignment accepted",
        set(&map, 1, 0)
    );

    report("Conflicting reassignment rejected",
        ueec_address_map_set(
            &map, 1, 0x401000
        ) == UEEC_ADDRESS_CONFLICT &&
        get(&map, 1, 0)
    );

    report("HEADER address assignment rejected",
        ueec_address_map_set(
            &map, 0, 0x400000
        ) == UEEC_ADDRESS_INVALID_SECTION
    );

    report("Metadata section address rejected",
        ueec_address_map_set(
            &map, 4, 0x405000
        ) == UEEC_ADDRESS_INVALID_SECTION_TYPE
    );

    report("Invalid local section rejected",
        ueec_address_map_set(
            &map,
            (uint16_t)mixed.section_count,
            0
        ) == UEEC_ADDRESS_INVALID_SECTION
    );

    report("NULL map rejected",
        ueec_address_map_set(
            NULL, 1, 0
        ) == UEEC_ADDRESS_INVALID_ARGUMENT
    );

    report("NULL address output rejected",
        ueec_address_map_get(
            &map, 1, NULL
        ) == UEEC_ADDRESS_INVALID_ARGUMENT
    );

    ueec_package_view unsupported = mixed;

    unsupported.package.machine = 0;

    report("Unsupported package preserves existing map",
        ueec_address_map_init(
            &map, &unsupported
        ) == UEEC_ADDRESS_INVALID_PACKAGE &&
        map.package == &mixed &&
        get(&map, 1, 0)
    );

    report("NULL package rejected",
        ueec_address_map_init(
            &map, NULL
        ) == UEEC_ADDRESS_INVALID_ARGUMENT
    );

    report("NULL initialization output rejected",
        ueec_address_map_init(
            NULL, &mixed
        ) == UEEC_ADDRESS_INVALID_ARGUMENT
    );

    report("Overlapping section rejected",
        init(&map, &mixed) &&
        set(&map, 1, 0x401000) &&
        ueec_address_map_set(
            &map, 2,
            0x401000 + code_size - 1
        ) == UEEC_ADDRESS_OVERLAP &&
        !map.present[2]
    );

    report("Reverse overlapping section rejected",
        init(&map, &mixed) &&
        set(&map, 2, 0x402000) &&
        ueec_address_map_set(
            &map, 1,
            0x402000 - code_size + 1
        ) == UEEC_ADDRESS_OVERLAP &&
        !map.present[1]
    );

    /*
     * Controlled in-memory views test defensive
     * address-map validation independently.
     */

    ueec_package_view padded = mixed;

    padded.sections[1].header.section_size =
        code_size + 16;

    report("Overlap with section padding rejected",
        init(&map, &padded) &&
        set(&map, 1, 0x401000) &&
        ueec_address_map_set(
            &map, 2, 0x401000 + code_size
        ) == UEEC_ADDRESS_OVERLAP
    );

    uint64_t maximum_base =
        UINT64_MAX - (code_size - 1);

    report("Maximum representable section range",
        init(&map, &mixed) &&
        set(&map, 1, maximum_base) &&
        get(&map, 1, maximum_base)
    );

    report("Complete section range overflow rejected",
        init(&map, &mixed) &&
        ueec_address_map_set(
            &map, 1, maximum_base + 1
        ) == UEEC_ADDRESS_OVERFLOW &&
        !map.present[1]
    );

    report("Memory-only BSS address accepted",
        init(&map, &bss) &&
        set(&map, 3, 0x500000) &&
        get(&map, 3, 0x500000)
    );

    report("BSS logical range overlap rejected",
        ueec_address_map_set(
            &map, 2, 0x500001
        ) == UEEC_ADDRESS_OVERLAP &&
        !map.present[2]
    );

    ueec_package_view alias = mixed;

    if (alias.section_count >=
            UEEC_MAX_PACKAGE_SECTIONS) {

        fprintf(stderr, "No test alias capacity\n");
        return 1;
    }

    size_t alias_index = alias.section_count++;

    alias.package.section_count =
        alias.section_count - 1;

    alias.sections[alias_index] =
        alias.sections[1];

    alias.global_sections[alias_index] =
        alias.global_sections[1];

    report("Shared global section conflict rejected",
        init(&map, &alias) &&
        set(&map, 1, 0x401000) &&
        ueec_address_map_set(
            &map,
            (uint16_t)alias_index,
            0x501000
        ) == UEEC_ADDRESS_CONFLICT
    );

    report("Shared global section identical range",
        set(
            &map,
            (uint16_t)alias_index,
            0x401000
        ) &&
        get(
            &map,
            (uint16_t)alias_index,
            0x401000
        )
    );

    ueec_package_view invalid = mixed;

    invalid.sections[1].header.section_size = 0;

    report("Zero-sized section rejected",
        init(&map, &invalid) &&
        ueec_address_map_set(
            &map, 1, 0x401000
        ) == UEEC_ADDRESS_INVALID_SIZE
    );

    invalid = mixed;

    invalid.sections[1].header.section_size = 1;
    invalid.sections[1].header.data_size = 2;

    report("Data exceeding section size rejected",
        init(&map, &invalid) &&
        ueec_address_map_set(
            &map, 1, 0x401000
        ) == UEEC_ADDRESS_INVALID_SIZE
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

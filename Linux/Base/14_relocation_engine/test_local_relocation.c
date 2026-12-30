#include "ueec_local_relocation.h"

#include <stdio.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

typedef struct {
    uint8_t data[256];
    size_t size;
    ueec_package_view package;
} fixture;

static void report(const char *name, bool ok)
{
    printf("%-52s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static bool load_fixture(
    const char *path,
    fixture *result
)
{
    FILE *file = fopen(path, "rb");

    if (!file)
        return false;

    result->size = fread(
        result->data, 1,
        sizeof(result->data), file
    );

    bool ok = fgetc(file) == EOF &&
              !ferror(file);

    fclose(file);

    if (!ok)
        return false;

    ueec_reader_view container;

    return ueec_read_container(
               result->data,
               result->size,
               &container
           ) == UEEC_WIRE_OK &&
           ueec_meta_read_package(
               &container, 0,
               &result->package
           ) == UEEC_WIRE_OK;
}

static bool empty_plan(
    const ueec_local_relocation_plan *plan
)
{
    return !plan->package &&
           !plan->count &&
           !plan->patches;
}

static bool set_address(
    ueec_address_map *map,
    uint16_t section,
    uint64_t address
)
{
    return ueec_address_map_set(
        map, section, address
    ) == UEEC_ADDRESS_OK;
}

static bool check_patch(
    const ueec_relocation_patch *patch,
    const ueec_package_view *package,
    uint16_t target,
    uint64_t target_offset,
    uint64_t target_address,
    uint16_t source,
    uint64_t source_offset,
    uint64_t value
)
{
    return
        patch->destination_local_section == target &&
        patch->destination_global_section ==
            package->global_sections[target] &&
        patch->destination_offset == target_offset &&
        patch->destination_address == target_address &&
        patch->source_local_section == source &&
        patch->source_global_section ==
            package->global_sections[source] &&
        patch->source_offset == source_offset &&
        patch->value == value;
}

static bool reject(
    const ueec_address_map *map,
    ueec_relocation_status expected
)
{
    ueec_local_relocation_plan plan = {0};

    ueec_relocation_status status =
        ueec_local_relocation_build(map, &plan);

    bool ok = status == expected &&
              empty_plan(&plan);

    ueec_local_relocation_destroy(&plan);

    return ok;
}

int main(void)
{
    fixture pair = {0};
    fixture bss = {0};
    fixture mixed = {0};
    fixture exit_program = {0};
    fixture app = {0};

    if (!load_fixture(
            "../11_elf_to_ueec/fixture_abs64_pair.ueec",
            &pair
        ) ||
        !load_fixture(
            "../11_elf_to_ueec/fixture_bss_abs64.ueec",
            &bss
        ) ||
        !load_fixture(
            "../11_elf_to_ueec/mixed.ueec",
            &mixed
        ) ||
        !load_fixture(
            "../11_elf_to_ueec/exit.ueec",
            &exit_program
        ) ||
        !load_fixture(
            "../11_elf_to_ueec/app.ueec",
            &app
        )) {

        fprintf(stderr, "Fixture loading failed\n");
        return 1;
    }

    uint8_t pair_original[256];
    uint8_t bss_original[256];
    uint8_t mixed_original[256];

    memcpy(pair_original, pair.data, pair.size);
    memcpy(bss_original, bss.data, bss.size);
    memcpy(mixed_original, mixed.data, mixed.size);

    ueec_address_map map;

    ueec_local_relocation_plan plan = {0};

    bool ready =
        ueec_address_map_init(
            &map, &pair.package
        ) == UEEC_ADDRESS_OK &&
        set_address(&map, 2, 0x402000) &&
        set_address(&map, 3, 0x403000);

    report("Initialize ABS64 pair address map", ready);

    bool built = ready &&
        ueec_local_relocation_build(
            &map, &plan
        ) == UEEC_RELOCATION_OK;

    report("Build two-record relocation plan",
        built &&
        plan.package == &pair.package &&
        plan.count == 2 &&
        plan.patches != NULL
    );

    bool two = built &&
               plan.count == 2 &&
               plan.patches != NULL;

    report("Zero addend relocation",
        two &&
        check_patch(
            &plan.patches[0], &pair.package,
            3, 0, 0x403000,
            2, 0, 0x402000
        )
    );

    report("Nonzero addend relocation",
        two &&
        check_patch(
            &plan.patches[1], &pair.package,
            3, 8, 0x403008,
            2, 2, 0x402002
        )
    );

    ueec_relocation_patch *saved = plan.patches;
    size_t saved_count = plan.count;

    report("Reject reuse of an existing plan",
        built &&
        ueec_local_relocation_build(
            &map, &plan
        ) == UEEC_RELOCATION_INVALID_ARGUMENT &&
        plan.patches == saved &&
        plan.count == saved_count
    );

    ueec_local_relocation_destroy(&plan);

    report("Destroy resets plan",
        empty_plan(&plan)
    );

    ueec_local_relocation_destroy(&plan);

    report("Repeated destruction is safe",
        empty_plan(&plan)
    );

    built = ready &&
        ueec_local_relocation_build(
            &map, &plan
        ) == UEEC_RELOCATION_OK;

    report("Deterministic plan regeneration",
        built &&
        plan.count == 2 &&
        check_patch(
            &plan.patches[0], &pair.package,
            3, 0, 0x403000,
            2, 0, 0x402000
        ) &&
        check_patch(
            &plan.patches[1], &pair.package,
            3, 8, 0x403008,
            2, 2, 0x402002
        )
    );

    ueec_local_relocation_destroy(&plan);

    ready =
        ueec_address_map_init(
            &map, &bss.package
        ) == UEEC_ADDRESS_OK &&
        set_address(&map, 2, 0x403000) &&
        set_address(&map, 3, 0x500000);

    built = ready &&
        ueec_local_relocation_build(
            &map, &plan
        ) == UEEC_RELOCATION_OK;

    report("Build BSS relocation plan",
        built &&
        plan.count == 2
    );

    report("Relocation to memory-only BSS",
        built &&
        plan.count == 2 &&
        check_patch(
            &plan.patches[0], &bss.package,
            2, 0, 0x403000,
            3, 0, 0x500000
        ) &&
        check_patch(
            &plan.patches[1], &bss.package,
            2, 8, 0x403008,
            3, 31, 0x50001f
        )
    );

    ueec_local_relocation_destroy(&plan);

    ready =
        ueec_address_map_init(
            &map, &mixed.package
        ) == UEEC_ADDRESS_OK &&
        set_address(&map, 2, 0x402000) &&
        set_address(&map, 3, 0x403000);

    built = ready &&
        ueec_local_relocation_build(
            &map, &plan
        ) == UEEC_RELOCATION_OK;

    report("Mixed container produces local patch only",
        built &&
        plan.count == 1 &&
        check_patch(
            &plan.patches[0], &mixed.package,
            3, 0, 0x403000,
            2, 2, 0x402002
        )
    );

    ueec_local_relocation_destroy(&plan);

    report("Mixed import slots remain unchanged",
        memcmp(
            mixed.data,
            mixed_original,
            mixed.size
        ) == 0
    );

    report("Container without relocation",
        ueec_address_map_init(
            &map, &exit_program.package
        ) == UEEC_ADDRESS_OK &&
        ueec_local_relocation_build(
            &map, &plan
        ) == UEEC_RELOCATION_OK &&
        plan.package == &exit_program.package &&
        plan.count == 0 &&
        plan.patches == NULL
    );

    ueec_local_relocation_destroy(&plan);

    report("Import-only container produces empty plan",
        ueec_address_map_init(
            &map, &app.package
        ) == UEEC_ADDRESS_OK &&
        ueec_local_relocation_build(
            &map, &plan
        ) == UEEC_RELOCATION_OK &&
        plan.package == &app.package &&
        plan.count == 0 &&
        plan.patches == NULL
    );

    ueec_local_relocation_destroy(&plan);

    report("Missing source address rejected",
        ueec_address_map_init(
            &map, &pair.package
        ) == UEEC_ADDRESS_OK &&
        set_address(&map, 3, 0x403000) &&
        reject(
            &map,
            UEEC_RELOCATION_MISSING_ADDRESS
        )
    );

    report("Missing destination address rejected",
        ueec_address_map_init(
            &map, &pair.package
        ) == UEEC_ADDRESS_OK &&
        set_address(&map, 2, 0x402000) &&
        reject(
            &map,
            UEEC_RELOCATION_MISSING_ADDRESS
        )
    );

    /*
     * Construct a deliberately invalid payload view.
     * The original container remains unchanged.
     */

    ueec_package_view invalid = pair.package;

    uint8_t invalid_payload[16];

    memcpy(
        invalid_payload,
        pair.package.sections[3].payload,
        sizeof(invalid_payload)
    );

    memset(invalid_payload, 0, 8);

    invalid_payload[0] = 7;

    invalid.sections[3].payload = invalid_payload;

    report("Invalid section-relative addend rejected",
        ueec_address_map_init(
            &map, &invalid
        ) == UEEC_ADDRESS_OK &&
        set_address(&map, 2, 0x402000) &&
        set_address(&map, 3, 0x403000) &&
        reject(
            &map,
            UEEC_RELOCATION_INVALID_METADATA
        )
    );

    /*
     * Deliberately corrupt the address map to test
     * defensive arithmetic and partial-plan cleanup.
     */

    ready =
        ueec_address_map_init(
            &map, &pair.package
        ) == UEEC_ADDRESS_OK &&
        set_address(&map, 2, 0x402000) &&
        set_address(&map, 3, 0x403000);

    map.addresses[2] = UINT64_MAX - 1;

    report("Source overflow discards partial plan",
        ready &&
        reject(
            &map,
            UEEC_RELOCATION_OVERFLOW
        )
    );

    ready =
        ueec_address_map_init(
            &map, &pair.package
        ) == UEEC_ADDRESS_OK &&
        set_address(&map, 2, 0x402000) &&
        set_address(&map, 3, 0x403000);

    map.addresses[3] = UINT64_MAX - 3;

    report("Destination patch range overflow rejected",
        ready &&
        reject(
            &map,
            UEEC_RELOCATION_OVERFLOW
        )
    );

    report("NULL address map rejected",
        reject(
            NULL,
            UEEC_RELOCATION_INVALID_ARGUMENT
        )
    );

    report("NULL output rejected",
        ueec_local_relocation_build(
            &map, NULL
        ) == UEEC_RELOCATION_INVALID_ARGUMENT
    );

    report("Original ABS64 pair remains unchanged",
        memcmp(
            pair.data, pair_original, pair.size
        ) == 0
    );

    report("Original BSS container remains unchanged",
        memcmp(
            bss.data, bss_original, bss.size
        ) == 0
    );

    report("Original mixed container remains unchanged",
        memcmp(
            mixed.data, mixed_original, mixed.size
        ) == 0
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

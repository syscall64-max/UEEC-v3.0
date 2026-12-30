#include "ueec_import_relocation.h"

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
    printf("%-50s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static bool read_fixture(
    const char *path,
    fixture *f
)
{
    FILE *file = fopen(path, "rb");

    if (!file)
        return false;

    f->size = fread(
        f->data, 1, sizeof(f->data), file
    );

    bool ok = fgetc(file) == EOF &&
              !ferror(file);

    fclose(file);

    if (!ok)
        return false;

    ueec_reader_view container;

    return ueec_read_container(
               f->data, f->size, &container
           ) == UEEC_WIRE_OK &&
           ueec_meta_read_package(
               &container, 0, &f->package
           ) == UEEC_WIRE_OK;
}

static bool empty(
    const ueec_import_relocation_plan *plan
)
{
    return plan->count == 0 &&
           plan->patches == NULL;
}

static bool rejects(
    const ueec_registry *registry,
    const ueec_binding_plan *bindings,
    const ueec_address_map *maps,
    size_t count,
    ueec_relocation_status expected
)
{
    ueec_import_relocation_plan plan = {0};

    ueec_relocation_status status =
        ueec_import_relocation_build(
            registry, bindings,
            maps, count, &plan
        );

    bool ok = status == expected && empty(&plan);

    ueec_import_relocation_destroy(&plan);

    return ok;
}

static bool matches(
    const ueec_import_patch *patch,
    uint16_t local,
    uint64_t offset,
    uint64_t destination,
    uint64_t symbol_offset,
    uint64_t value
)
{
    return patch->consumer_id == 0 &&
           patch->provider_id == 1 &&
           patch->destination_local_section ==
               local &&
           patch->destination_global_section ==
               local &&
           patch->destination_offset == offset &&
           patch->destination_address ==
               destination &&
           patch->symbol.local_section == 1 &&
           patch->symbol.global_section == 1 &&
           patch->symbol.section_type ==
               UEEC_SECTION_CODE &&
           patch->symbol.offset == symbol_offset &&
           patch->value == value;
}

int main(void)
{
    fixture app;
    fixture mixed;
    fixture math;
    fixture exit_program;

    if (!read_fixture(
            "../11_elf_to_ueec/app.ueec", &app
        ) ||
        !read_fixture(
            "../11_elf_to_ueec/mixed.ueec", &mixed
        ) ||
        !read_fixture(
            "../11_elf_to_ueec/libmath.ueec", &math
        ) ||
        !read_fixture(
            "../11_elf_to_ueec/exit.ueec",
            &exit_program
        )) {

        fprintf(stderr, "Fixture loading failed\n");

        return 1;
    }

    uint8_t app_original[256];
    uint8_t mixed_original[256];
    uint8_t math_original[256];

    memcpy(app_original, app.data, app.size);
    memcpy(mixed_original, mixed.data, mixed.size);
    memcpy(math_original, math.data, math.size);

    ueec_registry registry = {0};

    ueec_registry_id id = 0;

    ueec_binding_plan bindings = {0};

    ueec_import_relocation_plan plan = {0};

    ueec_address_map maps[2];

    bool ready =
        ueec_registry_add(
            &registry,
            (const uint8_t *)"math", 4,
            &math.package, &id
        ) == UEEC_REGISTRY_OK &&
        id == 1 &&
        ueec_binding_plan_build(
            &registry, &app.package, &bindings
        ) == UEEC_BINDING_OK &&
        bindings.count == 2 &&
        ueec_address_map_init(
            &maps[0], &app.package
        ) == UEEC_ADDRESS_OK &&
        ueec_address_map_init(
            &maps[1], &math.package
        ) == UEEC_ADDRESS_OK &&
        ueec_address_map_set(
            &maps[0], 2, 0x100000
        ) == UEEC_ADDRESS_OK &&
        ueec_address_map_set(
            &maps[1], 1, 0x200000
        ) == UEEC_ADDRESS_OK;

    report("Initialize application address maps", ready);

    if (!ready) {
        ueec_binding_plan_destroy(&bindings);
        return 1;
    }

    report("Build application import relocation plan",
        ueec_import_relocation_build(
            &registry, &bindings,
            maps, 2, &plan
        ) == UEEC_RELOCATION_OK &&
        plan.count == 2
    );

    report("Resolve add function address",
        plan.count == 2 &&
        matches(
            &plan.patches[0],
            2, 0, 0x100000,
            0, 0x200000
        )
    );

    report("Resolve multiply function address",
        plan.count == 2 &&
        matches(
            &plan.patches[1],
            2, 8, 0x100008,
            16, 0x200010
        )
    );

    ueec_import_patch *previous = plan.patches;

    report("Existing output plan preserved",
        ueec_import_relocation_build(
            &registry, &bindings,
            maps, 2, &plan
        ) == UEEC_RELOCATION_INVALID_ARGUMENT &&
        plan.patches == previous &&
        plan.count == 2
    );

    ueec_import_relocation_destroy(&plan);

    report("Destroy resets output", empty(&plan));

    ueec_import_relocation_destroy(&plan);

    report("Repeated destruction is safe", empty(&plan));

    ueec_address_map changed[2];

    memcpy(changed, maps, sizeof(changed));
    changed[0].present[2] = false;

    report("Missing destination address rejected",
        rejects(
            &registry, &bindings, changed, 2,
            UEEC_RELOCATION_MISSING_ADDRESS
        )
    );

    memcpy(changed, maps, sizeof(changed));
    changed[1].present[1] = false;

    report("Missing provider address rejected",
        rejects(
            &registry, &bindings, changed, 2,
            UEEC_RELOCATION_MISSING_ADDRESS
        )
    );

    memcpy(changed, maps, sizeof(changed));
    changed[1].package = &app.package;

    report("Incorrect provider package rejected",
        rejects(
            &registry, &bindings, changed, 2,
            UEEC_RELOCATION_INVALID_ADDRESS
        )
    );

    memcpy(changed, maps, sizeof(changed));
    changed[0].addresses[2] = 0x100001;

    report("Unaligned destination address rejected",
        rejects(
            &registry, &bindings, changed, 2,
            UEEC_RELOCATION_INVALID_ADDRESS
        )
    );

    /*
     * Deliberately corrupt the maps after initialization
     * to exercise defensive overflow handling.
     */

    memcpy(changed, maps, sizeof(changed));
    changed[1].addresses[1] = UINT64_MAX - 15;

    report("Provider overflow rolls back partial plan",
        rejects(
            &registry, &bindings, changed, 2,
            UEEC_RELOCATION_OVERFLOW
        )
    );

    memcpy(changed, maps, sizeof(changed));
    changed[0].addresses[2] = UINT64_MAX - 7;

    report("Destination overflow rolls back plan",
        rejects(
            &registry, &bindings, changed, 2,
            UEEC_RELOCATION_OVERFLOW
        )
    );

    ueec_symbol_binding records[2];

    ueec_binding_plan altered = bindings;

    altered.bindings = records;

    memcpy(records, bindings.bindings, sizeof(records));
    records[1].provider_id = 0;

    report("Root provider identifier rejected",
        rejects(
            &registry, &altered, maps, 2,
            UEEC_RELOCATION_INVALID_METADATA
        )
    );

    memcpy(records, bindings.bindings, sizeof(records));
    records[1].provider_id = 2;

    report("Unknown provider identifier rejected",
        rejects(
            &registry, &altered, maps, 2,
            UEEC_RELOCATION_INVALID_METADATA
        )
    );

    memcpy(records, bindings.bindings, sizeof(records));
    records[1].destination_offset = 1;

    report("Unaligned import offset rejected",
        rejects(
            &registry, &altered, maps, 2,
            UEEC_RELOCATION_INVALID_METADATA
        )
    );

    memcpy(records, bindings.bindings, sizeof(records));
    records[1].destination_global_section = 99;

    report("Incorrect destination mapping rejected",
        rejects(
            &registry, &altered, maps, 2,
            UEEC_RELOCATION_INVALID_METADATA
        )
    );

    memcpy(records, bindings.bindings, sizeof(records));
    records[1].symbol.global_section = 99;

    report("Incorrect provider mapping rejected",
        rejects(
            &registry, &altered, maps, 2,
            UEEC_RELOCATION_INVALID_METADATA
        )
    );

    memcpy(records, bindings.bindings, sizeof(records));
    records[1].symbol.offset =
        math.package.sections[1].header.data_size;

    report("Out-of-range symbol offset rejected",
        rejects(
            &registry, &altered, maps, 2,
            UEEC_RELOCATION_INVALID_METADATA
        )
    );

    memcpy(records, bindings.bindings, sizeof(records));
    records[1].symbol.section_type =
        UEEC_SECTION_INIT_DATA;

    report("Incorrect symbol section type rejected",
        rejects(
            &registry, &altered, maps, 2,
            UEEC_RELOCATION_INVALID_METADATA
        )
    );

    report("Incorrect address map count rejected",
        rejects(
            &registry, &bindings, maps, 1,
            UEEC_RELOCATION_INVALID_ARGUMENT
        )
    );

    report("NULL registry rejected",
        rejects(
            NULL, &bindings, maps, 2,
            UEEC_RELOCATION_INVALID_ARGUMENT
        )
    );

    report("NULL binding plan rejected",
        rejects(
            &registry, NULL, maps, 2,
            UEEC_RELOCATION_INVALID_ARGUMENT
        )
    );

    ueec_binding_plan_destroy(&bindings);

    ready =
        ueec_binding_plan_build(
            &registry, &mixed.package, &bindings
        ) == UEEC_BINDING_OK &&
        bindings.count == 2 &&
        ueec_address_map_init(
            &maps[0], &mixed.package
        ) == UEEC_ADDRESS_OK &&
        ueec_address_map_set(
            &maps[0], 3, 0x300000
        ) == UEEC_ADDRESS_OK;

    report("Initialize mixed package bindings", ready);

    report("Build mixed import relocation plan",
        ready &&
        ueec_import_relocation_build(
            &registry, &bindings,
            maps, 2, &plan
        ) == UEEC_RELOCATION_OK &&
        plan.count == 2
    );

    report("Mixed package add binding",
        plan.count == 2 &&
        matches(
            &plan.patches[0],
            3, 8, 0x300008,
            0, 0x200000
        )
    );

    report("Mixed package multiply binding",
        plan.count == 2 &&
        matches(
            &plan.patches[1],
            3, 16, 0x300010,
            16, 0x200010
        )
    );

    ueec_import_relocation_destroy(&plan);
    ueec_binding_plan_destroy(&bindings);

    ueec_registry unused = {0};

    report("Program without imports produces empty plan",
        ueec_address_map_init(
            &maps[0], &exit_program.package
        ) == UEEC_ADDRESS_OK &&
        ueec_binding_plan_build(
            &unused, &exit_program.package,
            &bindings
        ) == UEEC_BINDING_OK &&
        ueec_import_relocation_build(
            &unused, &bindings,
            maps, 1, &plan
        ) == UEEC_RELOCATION_OK &&
        empty(&plan)
    );

    ueec_import_relocation_destroy(&plan);
    ueec_binding_plan_destroy(&bindings);

    report("Application artifact unchanged",
        memcmp(
            app.data, app_original, app.size
        ) == 0
    );

    report("Mixed artifact unchanged",
        memcmp(
            mixed.data, mixed_original, mixed.size
        ) == 0
    );

    report("Library artifact unchanged",
        memcmp(
            math.data, math_original, math.size
        ) == 0
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

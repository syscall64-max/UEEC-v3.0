#include "ueec_patch_plan.h"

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

static bool empty(const ueec_patch_plan *plan)
{
    return plan->count == 0 &&
           plan->patches == NULL;
}

static bool rejects(
    const ueec_local_plan_entry *locals,
    size_t count,
    const ueec_import_relocation_plan *imports,
    ueec_patch_plan_status expected
)
{
    ueec_patch_plan plan = {0};

    ueec_patch_plan_status status =
        ueec_patch_plan_build(
            locals, count, imports, &plan
        );

    bool ok = status == expected && empty(&plan);

    ueec_patch_plan_destroy(&plan);

    return ok;
}

int main(void)
{
    fixture mixed;
    fixture math;

    if (!read_fixture(
            "../11_elf_to_ueec/mixed.ueec", &mixed
        ) ||
        !read_fixture(
            "../11_elf_to_ueec/libmath.ueec", &math
        )) {

        fprintf(stderr, "Fixture loading failed\n");

        return 1;
    }

    uint8_t mixed_original[256];
    uint8_t math_original[256];

    memcpy(mixed_original, mixed.data, mixed.size);
    memcpy(math_original, math.data, math.size);

    ueec_registry registry = {0};

    ueec_registry_id id = 0;

    ueec_binding_plan bindings = {0};
    ueec_local_relocation_plan local = {0};
    ueec_import_relocation_plan imports = {0};
    ueec_patch_plan plan = {0};

    ueec_address_map maps[2];

    bool ready =
        ueec_registry_add(
            &registry,
            (const uint8_t *)"math", 4,
            &math.package, &id
        ) == UEEC_REGISTRY_OK &&
        id == 1 &&
        ueec_binding_plan_build(
            &registry, &mixed.package, &bindings
        ) == UEEC_BINDING_OK &&
        ueec_address_map_init(
            &maps[0], &mixed.package
        ) == UEEC_ADDRESS_OK &&
        ueec_address_map_init(
            &maps[1], &math.package
        ) == UEEC_ADDRESS_OK &&
        ueec_address_map_set(
            &maps[0], 2, 0x402000
        ) == UEEC_ADDRESS_OK &&
        ueec_address_map_set(
            &maps[0], 3, 0x403000
        ) == UEEC_ADDRESS_OK &&
        ueec_address_map_set(
            &maps[1], 1, 0x500000
        ) == UEEC_ADDRESS_OK &&
        ueec_local_relocation_build(
            &maps[0], &local
        ) == UEEC_RELOCATION_OK &&
        local.count == 1 &&
        ueec_import_relocation_build(
            &registry, &bindings,
            maps, 2, &imports
        ) == UEEC_RELOCATION_OK &&
        imports.count == 2;

    report("Initialize real mixed relocation plans", ready);

    if (!ready)
        goto done;

    ueec_local_plan_entry entry = {
        .id = 0,
        .plan = &local
    };

    report("Build combined three-patch plan",
        ueec_patch_plan_build(
            &entry, 1, &imports, &plan
        ) == UEEC_PATCH_PLAN_OK &&
        plan.count == 3
    );

    report("Local ABS64 normalized correctly",
        plan.count == 3 &&
        plan.patches[0].kind == UEEC_PATCH_LOCAL &&
        plan.patches[0].consumer_id == 0 &&
        plan.patches[0].provider_id == 0 &&
        plan.patches[0].destination_local_section == 3 &&
        plan.patches[0].source_local_section == 2 &&
        plan.patches[0].source_offset == 2 &&
        plan.patches[0].destination_address == 0x403000 &&
        plan.patches[0].value == 0x402002
    );

    report("Import add normalized correctly",
        plan.count == 3 &&
        plan.patches[1].kind == UEEC_PATCH_IMPORT &&
        plan.patches[1].consumer_id == 0 &&
        plan.patches[1].provider_id == 1 &&
        plan.patches[1].destination_address == 0x403008 &&
        plan.patches[1].value == 0x500000
    );

    report("Import multiply normalized correctly",
        plan.count == 3 &&
        plan.patches[2].kind == UEEC_PATCH_IMPORT &&
        plan.patches[2].provider_id == 1 &&
        plan.patches[2].destination_address == 0x403010 &&
        plan.patches[2].value == 0x500010
    );

    ueec_patch_record *previous = plan.patches;

    report("Existing output preserved",
        ueec_patch_plan_build(
            &entry, 1, &imports, &plan
        ) == UEEC_PATCH_PLAN_INVALID_ARGUMENT &&
        plan.patches == previous &&
        plan.count == 3
    );

    ueec_patch_plan_destroy(&plan);

    report("Destroy resets plan", empty(&plan));

    ueec_patch_plan_destroy(&plan);

    report("Repeated destruction is safe", empty(&plan));

    ueec_import_patch imported[2] = {
        imports.patches[1],
        imports.patches[0]
    };

    ueec_import_relocation_plan changed_imports = {
        .count = 2,
        .patches = imported
    };

    report("Unsorted inputs produce sorted output",
        ueec_patch_plan_build(
            &entry, 1, &changed_imports, &plan
        ) == UEEC_PATCH_PLAN_OK &&
        plan.count == 3 &&
        plan.patches[0].destination_address == 0x403000 &&
        plan.patches[1].destination_address == 0x403008 &&
        plan.patches[2].destination_address == 0x403010
    );

    ueec_patch_plan_destroy(&plan);

    imported[0] = imports.patches[0];
    imported[1] = imports.patches[1];

    imported[0].destination_address = 0x403000;

    report("Local/import exact overlap rejected",
        rejects(
            &entry, 1, &changed_imports,
            UEEC_PATCH_PLAN_CONFLICT
        )
    );

    imported[0] = imports.patches[0];

    ueec_relocation_patch modified = local.patches[0];

    ueec_local_relocation_plan changed_local = {
        .package = local.package,
        .count = 1,
        .patches = &modified
    };

    ueec_local_plan_entry changed_entry = {
        .id = 0,
        .plan = &changed_local
    };

    modified.destination_address = 0x403004;

    report("Partial local/import overlap rejected",
        rejects(
            &changed_entry, 1, &imports,
            UEEC_PATCH_PLAN_CONFLICT
        )
    );

    imported[1].destination_address =
        imported[0].destination_address;

    report("Duplicate import destinations rejected",
        rejects(
            &entry, 1, &changed_imports,
            UEEC_PATCH_PLAN_CONFLICT
        )
    );

    imported[1] = imports.patches[1];
    imported[1].consumer_id = 1;
    imported[1].destination_address =
        imported[0].destination_address;

    report("Cross-package destination conflict rejected",
        rejects(
            &entry, 1, &changed_imports,
            UEEC_PATCH_PLAN_CONFLICT
        )
    );

    modified = local.patches[0];
    modified.destination_address = 0x604000;

    ueec_local_plan_entry multiple[2] = {
        {0, &local},
        {1, &changed_local}
    };

    ueec_import_relocation_plan no_imports = {0};

    report("Equal global indexes at distinct addresses",
        ueec_patch_plan_build(
            multiple, 2, &no_imports, &plan
        ) == UEEC_PATCH_PLAN_OK &&
        plan.count == 2 &&
        plan.patches[0].consumer_id == 0 &&
        plan.patches[1].consumer_id == 1 &&
        plan.patches[0].destination_global_section ==
            plan.patches[1].destination_global_section
    );

    ueec_patch_plan_destroy(&plan);

    modified.destination_address =
        local.patches[0].destination_address;

    report("Cross-package local conflict rejected",
        rejects(
            multiple, 2, &no_imports,
            UEEC_PATCH_PLAN_CONFLICT
        )
    );

    multiple[1].id = 0;

    report("Duplicate consumer plan rejected",
        rejects(
            multiple, 2, &no_imports,
            UEEC_PATCH_PLAN_INVALID_ARGUMENT
        )
    );

    modified = local.patches[0];

    modified.destination_address = UINT64_MAX - 7;

    report("Maximum valid patch range accepted",
        ueec_patch_plan_build(
            &changed_entry, 1, &no_imports, &plan
        ) == UEEC_PATCH_PLAN_OK &&
        plan.count == 1 &&
        plan.patches[0].destination_address ==
            UINT64_MAX - 7
    );

    ueec_patch_plan_destroy(&plan);

    modified.destination_address = UINT64_MAX - 6;

    report("Patch address overflow rejected",
        rejects(
            &changed_entry, 1, &no_imports,
            UEEC_PATCH_PLAN_OVERFLOW
        )
    );

    modified = local.patches[0];
    modified.destination_offset = UINT64_MAX;

    report("Patch offset overflow rejected",
        rejects(
            &changed_entry, 1, &no_imports,
            UEEC_PATCH_PLAN_OVERFLOW
        )
    );

    modified = local.patches[0];
    modified.destination_global_section = 0;

    report("Invalid global section rejected",
        rejects(
            &changed_entry, 1, &no_imports,
            UEEC_PATCH_PLAN_INVALID_RECORD
        )
    );

    imported[0] = imports.patches[0];
    imported[1] = imports.patches[1];
    imported[0].provider_id = 0;

    report("Root import provider rejected",
        rejects(
            &entry, 1, &changed_imports,
            UEEC_PATCH_PLAN_INVALID_RECORD
        )
    );

    imported[0] = imports.patches[0];
    imported[0].destination_address = 0x403009;

    report("Unaligned import destination rejected",
        rejects(
            &entry, 1, &changed_imports,
            UEEC_PATCH_PLAN_INVALID_RECORD
        )
    );

    report("Local-only patch plan",
        ueec_patch_plan_build(
            &entry, 1, &no_imports, &plan
        ) == UEEC_PATCH_PLAN_OK &&
        plan.count == 1 &&
        plan.patches[0].kind == UEEC_PATCH_LOCAL
    );

    ueec_patch_plan_destroy(&plan);

    report("Import-only patch plan",
        ueec_patch_plan_build(
            NULL, 0, &imports, &plan
        ) == UEEC_PATCH_PLAN_OK &&
        plan.count == 2
    );

    ueec_patch_plan_destroy(&plan);

    report("Empty patch plan",
        ueec_patch_plan_build(
            NULL, 0, &no_imports, &plan
        ) == UEEC_PATCH_PLAN_OK &&
        empty(&plan)
    );

    report("NULL local entries rejected",
        rejects(
            NULL, 1, &imports,
            UEEC_PATCH_PLAN_INVALID_ARGUMENT
        )
    );

    report("NULL imports rejected",
        rejects(
            &entry, 1, NULL,
            UEEC_PATCH_PLAN_INVALID_ARGUMENT
        )
    );

    report("Original input plans unchanged",
        local.count == 1 &&
        imports.count == 2 &&
        local.patches[0].destination_address == 0x403000 &&
        imports.patches[0].destination_address == 0x403008 &&
        imports.patches[1].destination_address == 0x403010
    );

    report("Original mixed container unchanged",
        memcmp(
            mixed.data, mixed_original, mixed.size
        ) == 0
    );

    report("Original library container unchanged",
        memcmp(
            math.data, math_original, math.size
        ) == 0
    );

done:

    ueec_patch_plan_destroy(&plan);
    ueec_import_relocation_destroy(&imports);
    ueec_local_relocation_destroy(&local);
    ueec_binding_plan_destroy(&bindings);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

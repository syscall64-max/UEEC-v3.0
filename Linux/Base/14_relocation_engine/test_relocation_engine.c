#include "ueec_relocation_engine.h"

#include <stdio.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

typedef struct {
    uint8_t data[512];
    uint8_t original[512];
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

    memcpy(f->original, f->data, f->size);

    ueec_reader_view container;

    return ueec_read_container(
               f->data, f->size, &container
           ) == UEEC_WIRE_OK &&
           ueec_meta_read_package(
               &container, 0, &f->package
           ) == UEEC_WIRE_OK;
}

static bool unchanged(const fixture *f)
{
    return memcmp(
        f->data, f->original, f->size
    ) == 0;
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

static bool reject(
    const ueec_registry *registry,
    const ueec_package_view *root,
    const ueec_address_map *maps,
    size_t count,
    ueec_engine_status expected
)
{
    ueec_patch_plan plan = {0};

    ueec_engine_status status =
        ueec_relocation_prepare(
            registry, root, maps, count, &plan
        );

    bool ok =
        status == expected &&
        plan.count == 0 &&
        plan.patches == NULL;

    ueec_patch_plan_destroy(&plan);

    return ok;
}

static bool apply_fixture(
    const fixture *f,
    uint16_t local,
    uint64_t address,
    const ueec_patch_plan *plan,
    const uint8_t *expected,
    size_t size
)
{
    if (local >= f->package.section_count ||
        size > 64)
        return false;

    const ueec_reader_section *section =
        &f->package.sections[local];

    if (!section->payload ||
        section->header.data_size != size ||
        section->storage.kind != UEEC_STORAGE_FILE ||
        section->storage.file_data_size < size)
        return false;

    uint8_t data[80];

    memset(data, 0xa5, sizeof(data));

    memcpy(data + 8, section->payload, size);

    ueec_patch_buffer buffer = {
        .consumer_id = 0,
        .local_section = local,
        .global_section =
            f->package.global_sections[local],
        .address = address,
        .data = data + 8,
        .size = size
    };

    if (ueec_patch_apply(
            plan, &buffer, 1
        ) != UEEC_APPLY_OK ||
        memcmp(data + 8, expected, size) != 0)
        return false;

    for (size_t i = 0; i < 8; ++i) {

        if (data[i] != 0xa5)
            return false;
    }

    for (size_t i = 8 + size;
         i < sizeof(data);
         ++i) {

        if (data[i] != 0xa5)
            return false;
    }

    return true;
}

static bool register_library(
    ueec_registry *registry,
    const char *name,
    const fixture *f
)
{
    ueec_registry_id id;

    size_t expected = registry->count + 1;

    return ueec_registry_add(
               registry,
               (const uint8_t *)name,
               strlen(name),
               &f->package, &id
           ) == UEEC_REGISTRY_OK &&
           id == expected;
}

int main(void)
{
    fixture pair;
    fixture bss;
    fixture mixed;
    fixture app;
    fixture math;
    fixture exit_program;

    if (!read_fixture(
            "../11_elf_to_ueec/fixture_abs64_pair.ueec",
            &pair
        ) ||
        !read_fixture(
            "../11_elf_to_ueec/fixture_bss_abs64.ueec",
            &bss
        ) ||
        !read_fixture(
            "../11_elf_to_ueec/mixed.ueec", &mixed
        ) ||
        !read_fixture(
            "../11_elf_to_ueec/app.ueec", &app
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

    ueec_registry registry = {0};
    ueec_registry empty = {0};

    ueec_address_map maps[3] = {0};

    ueec_patch_plan plan = {0};

    /*
     * Mixed local relocation and named imports.
     */

    bool ready =
        register_library(&registry, "math", &math) &&
        ueec_address_map_init(
            &maps[0], &mixed.package
        ) == UEEC_ADDRESS_OK &&
        ueec_address_map_init(
            &maps[1], &math.package
        ) == UEEC_ADDRESS_OK &&
        set_address(&maps[0], 2, 0x402000) &&
        set_address(&maps[0], 3, 0x403000) &&
        set_address(&maps[1], 1, 0x500000);

    report("Initialize mixed integration environment", ready);

    if (!ready)
        goto done;

    report("Prepare complete mixed relocation plan",
        ueec_relocation_prepare(
            &registry, &mixed.package,
            maps, 2, &plan
        ) == UEEC_ENGINE_OK &&
        plan.count == 3
    );

    const uint8_t mixed_expected[] = {
        0x02, 0x20, 0x40, 0, 0, 0, 0, 0,
        0x00, 0x00, 0x50, 0, 0, 0, 0, 0,
        0x10, 0x00, 0x50, 0, 0, 0, 0, 0
    };

    report("Mixed fixture complete byte comparison",
        plan.count == 3 &&
        apply_fixture(
            &mixed, 3, 0x403000,
            &plan,
            mixed_expected,
            sizeof(mixed_expected)
        )
    );

    report("Preparation does not modify source container",
        unchanged(&mixed)
    );

    ueec_patch_record *previous = plan.patches;

    report("Existing integrated output preserved",
        ueec_relocation_prepare(
            &registry, &mixed.package,
            maps, 2, &plan
        ) == UEEC_ENGINE_INVALID_ARGUMENT &&
        plan.count == 3 &&
        plan.patches == previous
    );

    ueec_patch_plan_destroy(&plan);

    ueec_address_map changed[3];

    memcpy(changed, maps, sizeof(changed));

    changed[0].present[2] = false;

    report("Missing local source address rejected",
        reject(
            &registry, &mixed.package,
            changed, 2,
            UEEC_ENGINE_MISSING_ADDRESS
        )
    );

    memcpy(changed, maps, sizeof(changed));

    changed[1].present[1] = false;

    report("Missing imported symbol address rejected",
        reject(
            &registry, &mixed.package,
            changed, 2,
            UEEC_ENGINE_MISSING_ADDRESS
        )
    );

    memcpy(changed, maps, sizeof(changed));

    changed[1].addresses[1] = 0x403000;

    report("Cross-package section overlap rejected",
        reject(
            &registry, &mixed.package,
            changed, 2,
            UEEC_ENGINE_ADDRESS_OVERLAP
        )
    );

    memcpy(changed, maps, sizeof(changed));

    changed[1].addresses[1] = UINT64_MAX;

    report("Complete resident range overflow rejected",
        reject(
            &registry, &mixed.package,
            changed, 2,
            UEEC_ENGINE_OVERFLOW
        )
    );

    memcpy(changed, maps, sizeof(changed));

    changed[1].package = &app.package;

    report("Registry/address-map mismatch rejected",
        reject(
            &registry, &mixed.package,
            changed, 2,
            UEEC_ENGINE_INVALID_ADDRESS
        )
    );

    report("Incorrect root address map rejected",
        reject(
            &registry, &app.package,
            maps, 2,
            UEEC_ENGINE_INVALID_ADDRESS
        )
    );

    report("Missing required library rejected",
        reject(
            &empty, &mixed.package,
            maps, 1,
            UEEC_ENGINE_BINDING_ERROR
        )
    );

    report("Incorrect map count rejected",
        reject(
            &registry, &mixed.package,
            maps, 1,
            UEEC_ENGINE_INVALID_ARGUMENT
        )
    );

    report("NULL registry rejected",
        reject(
            NULL, &mixed.package,
            maps, 2,
            UEEC_ENGINE_INVALID_ARGUMENT
        )
    );

    report("NULL root rejected",
        reject(
            &registry, NULL,
            maps, 2,
            UEEC_ENGINE_INVALID_ARGUMENT
        )
    );

    /*
     * Unreachable registry entries require no map.
     */

    report("Register unused library alias",
        register_library(
            &registry, "unused", &math
        )
    );

    report("Unused library map may remain absent",
        ueec_relocation_prepare(
            &registry, &mixed.package,
            maps, 3, &plan
        ) == UEEC_ENGINE_OK &&
        plan.count == 3
    );

    ueec_patch_plan_destroy(&plan);

    /*
     * Local ABS64 pair.
     */

    ready =
        ueec_address_map_init(
            &maps[0], &pair.package
        ) == UEEC_ADDRESS_OK &&
        set_address(&maps[0], 2, 0x402000) &&
        set_address(&maps[0], 3, 0x403000);

    const uint8_t pair_expected[] = {
        0x00, 0x20, 0x40, 0, 0, 0, 0, 0,
        0x02, 0x20, 0x40, 0, 0, 0, 0, 0
    };

    report("Prepare local ABS64 pair",
        ready &&
        ueec_relocation_prepare(
            &empty, &pair.package,
            maps, 1, &plan
        ) == UEEC_ENGINE_OK &&
        plan.count == 2
    );

    report("Local ABS64 exact byte comparison",
        plan.count == 2 &&
        apply_fixture(
            &pair, 3, 0x403000,
            &plan, pair_expected,
            sizeof(pair_expected)
        )
    );

    ueec_patch_plan_destroy(&plan);

    /*
     * References into memory-only BSS.
     */

    ready =
        ueec_address_map_init(
            &maps[0], &bss.package
        ) == UEEC_ADDRESS_OK &&
        set_address(&maps[0], 2, 0x403000) &&
        set_address(&maps[0], 3, 0x500000);

    const uint8_t bss_expected[] = {
        0x00, 0x00, 0x50, 0, 0, 0, 0, 0,
        0x1f, 0x00, 0x50, 0, 0, 0, 0, 0
    };

    report("Prepare memory-only BSS references",
        ready &&
        ueec_relocation_prepare(
            &empty, &bss.package,
            maps, 1, &plan
        ) == UEEC_ENGINE_OK &&
        plan.count == 2
    );

    report("BSS reference exact byte comparison",
        plan.count == 2 &&
        apply_fixture(
            &bss, 2, 0x403000,
            &plan, bss_expected,
            sizeof(bss_expected)
        )
    );

    ueec_patch_plan_destroy(&plan);

    /*
     * Import-only application.
     */

    ready =
        ueec_address_map_init(
            &maps[0], &app.package
        ) == UEEC_ADDRESS_OK &&
        set_address(&maps[0], 2, 0x403000);

    const uint8_t app_expected[] = {
        0x00, 0x00, 0x50, 0, 0, 0, 0, 0,
        0x10, 0x00, 0x50, 0, 0, 0, 0, 0
    };

    report("Prepare named imports only",
        ready &&
        ueec_relocation_prepare(
            &registry, &app.package,
            maps, 3, &plan
        ) == UEEC_ENGINE_OK &&
        plan.count == 2
    );

    report("Application imports exact byte comparison",
        plan.count == 2 &&
        apply_fixture(
            &app, 2, 0x403000,
            &plan, app_expected,
            sizeof(app_expected)
        )
    );

    ueec_patch_plan_destroy(&plan);

    report("Relocation-free program produces empty plan",
        ueec_address_map_init(
            &maps[0], &exit_program.package
        ) == UEEC_ADDRESS_OK &&
        ueec_relocation_prepare(
            &empty, &exit_program.package,
            maps, 1, &plan
        ) == UEEC_ENGINE_OK &&
        plan.count == 0 &&
        plan.patches == NULL
    );

    report("All original containers remain unchanged",
        unchanged(&pair) &&
        unchanged(&bss) &&
        unchanged(&mixed) &&
        unchanged(&app) &&
        unchanged(&math) &&
        unchanged(&exit_program)
    );

done:

    ueec_patch_plan_destroy(&plan);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

#include "ueec_relocation_engine.h"

#include <stdio.h>
#include <string.h>

enum {
    LIBRARIES = 12
};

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
    printf("%-55s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static bool parse_fixture(fixture *f)
{
    ueec_reader_view container;
    ueec_package_validation_summary summary;

    memcpy(f->original, f->data, f->size);

    return ueec_read_container(
               f->data, f->size, &container
           ) == UEEC_WIRE_OK &&
           ueec_meta_read_package(
               &container, 0, &f->package
           ) == UEEC_WIRE_OK &&
           ueec_validate_package_metadata(
               &f->package, &summary
           ) == UEEC_META_OK;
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

    return ok && parse_fixture(f);
}

static const ueec_reader_section *find_section(
    const fixture *f,
    uint16_t type
)
{
    for (size_t i = 1;
         i < f->package.section_count;
         ++i) {

        if (f->package.sections[i].header.type == type)
            return &f->package.sections[i];
    }

    return NULL;
}

static void put_le(
    uint8_t **cursor,
    uint64_t value,
    size_t width
)
{
    for (size_t i = 0; i < width; ++i) {

        *(*cursor)++ = (uint8_t)value;

        value >>= 8;
    }
}

static bool make_bridge(
    const fixture *math,
    const fixture *mixed,
    const char *dependency,
    fixture *result
)
{
    if (strlen(dependency) != 4)
        return false;

    const uint16_t types[] = {
        UEEC_SECTION_CODE,
        UEEC_SECTION_CONSTANT_DATA,
        UEEC_SECTION_INIT_DATA,
        UEEC_SECTION_RELOCATION,
        UEEC_SECTION_EXPORT,
        UEEC_SECTION_IMPORT
    };

    const ueec_reader_section *parts[] = {
        find_section(math, types[0]),
        find_section(mixed, types[1]),
        find_section(mixed, types[2]),
        find_section(mixed, types[3]),
        find_section(math, types[4]),
        find_section(mixed, types[5])
    };

    const size_t section_count = 6;
    const size_t metadata_size = 101;

    size_t total = metadata_size;

    for (size_t i = 0; i < section_count; ++i) {

        if (!parts[i] ||
            !parts[i]->payload ||
            parts[i]->header.data_size > UINT16_MAX ||
            parts[i]->header.data_size >
                sizeof(result->data) - total)
            return false;

        total += (size_t)parts[i]->header.data_size;
    }

    if (parts[5]->header.data_size < 12 ||
        parts[5]->payload[6] != 4 ||
        parts[5]->payload[7] != 0 ||
        memcmp(parts[5]->payload + 8, "math", 4) != 0)
        return false;

    uint8_t *cursor = result->data;

    memcpy(cursor, "UEEC", 4);
    cursor += 4;

    *cursor++ = 1;
    *cursor++ = 0;

    put_le(&cursor, 1, 2);
    put_le(&cursor, 1, 2);

    uint64_t package =
        (UINT64_C(1) << 2) |
        (UINT64_C(1) << 4) |
        (UINT64_C(10) << 15) |
        (UINT64_C(2) << 27) |
        (UINT64_C(2) << 31) |
        (UINT64_C(6) << 42);

    put_le(&cursor, package, 6);

    for (size_t i = 1; i <= section_count; ++i) {

        put_le(&cursor, 0, 2);
        put_le(&cursor, i, 4);
    }

    put_le(&cursor, UEEC_SECTION_HEADER, 2);
    put_le(&cursor, metadata_size, 2);
    put_le(&cursor, metadata_size, 2);

    for (size_t i = 0; i < section_count; ++i) {

        uint64_t size = parts[i]->header.data_size;

        put_le(&cursor, types[i], 2);
        put_le(&cursor, size, 2);
        put_le(&cursor, size, 2);
    }

    *cursor++ = 4;

    put_le(&cursor, 0, 2);

    memcpy(cursor, "node", 4);
    cursor += 4;

    if ((size_t)(cursor - result->data) != metadata_size)
        return false;

    for (size_t i = 0; i < section_count; ++i) {

        size_t size =
            (size_t)parts[i]->header.data_size;

        memcpy(cursor, parts[i]->payload, size);

        if (i == 5)
            memcpy(cursor + 8, dependency, 4);

        cursor += size;
    }

    result->size = total;

    return (size_t)(cursor - result->data) == total &&
           parse_fixture(result);
}

static uint64_t base(size_t id)
{
    return UINT64_C(0x100000) +
           (uint64_t)id * UINT64_C(0x10000);
}

static bool reject(
    const ueec_registry *registry,
    const fixture *root,
    const ueec_address_map *maps,
    size_t count,
    ueec_engine_status expected
)
{
    ueec_patch_plan plan = {0};

    bool ok =
        ueec_relocation_prepare(
            registry, &root->package,
            maps, count, &plan
        ) == expected &&
        plan.count == 0 &&
        plan.patches == NULL;

    ueec_patch_plan_destroy(&plan);

    return ok;
}

int main(void)
{
    fixture app;
    fixture mixed;
    fixture math;

    if (!read_fixture(
            "../11_elf_to_ueec/app.ueec", &app
        ) ||
        !read_fixture(
            "../11_elf_to_ueec/mixed.ueec", &mixed
        ) ||
        !read_fixture(
            "../11_elf_to_ueec/libmath.ueec", &math
        )) {

        fprintf(stderr, "Fixture loading failed\n");

        return 1;
    }

    fixture chain[LIBRARIES - 1];

    char names[LIBRARIES][5];

    memcpy(names[0], "math", 5);

    bool ready = true;

    for (size_t i = 1; i < LIBRARIES; ++i) {

        if (snprintf(
                names[i], sizeof(names[i]),
                "L%03zu", i + 1
            ) != 4)
            ready = false;
    }

    for (size_t i = 0; i < LIBRARIES - 1; ++i) {

        if (!make_bridge(
                &math, &mixed,
                names[i + 1],
                &chain[i]
            ))
            ready = false;
    }

    report("Generate eleven mixed library containers", ready);

    if (!ready)
        return 1;

    ueec_registry registry = {0};

    ueec_address_map maps[LIBRARIES + 1] = {0};

    ready =
        ueec_address_map_init(
            &maps[0], &app.package
        ) == UEEC_ADDRESS_OK &&
        ueec_address_map_set(
            &maps[0], 2, base(0) + 0x2000
        ) == UEEC_ADDRESS_OK;

    for (size_t i = 0;
         ready && i < LIBRARIES;
         ++i) {

        const fixture *f =
            i < LIBRARIES - 1
                ? &chain[i] : &math;

        ueec_registry_id id;

        ready =
            ueec_registry_add(
                &registry,
                (const uint8_t *)names[i],
                4, &f->package, &id
            ) == UEEC_REGISTRY_OK &&
            id == i + 1 &&
            ueec_address_map_init(
                &maps[id], &f->package
            ) == UEEC_ADDRESS_OK &&
            ueec_address_map_set(
                &maps[id], 1, base(id)
            ) == UEEC_ADDRESS_OK;

        if (ready && i < LIBRARIES - 1) {

            ready =
                ueec_address_map_set(
                    &maps[id], 2, base(id) + 0x1000
                ) == UEEC_ADDRESS_OK &&
                ueec_address_map_set(
                    &maps[id], 3, base(id) + 0x2000
                ) == UEEC_ADDRESS_OK;
        }
    }

    report("Register and map twelve-library chain",
        ready && registry.count == LIBRARIES
    );

    if (!ready)
        return 1;

    ueec_patch_plan plan = {0};

    bool prepared =
        ueec_relocation_prepare(
            &registry, &app.package,
            maps, LIBRARIES + 1, &plan
        ) == UEEC_ENGINE_OK;

    report("Prepare complete transitive relocation plan",
        prepared && plan.count == 35
    );

    size_t local_count = 0;
    size_t import_count = 0;

    for (size_t i = 0; i < plan.count; ++i) {

        if (plan.patches[i].kind == UEEC_PATCH_LOCAL)
            ++local_count;
        else if (plan.patches[i].kind == UEEC_PATCH_IMPORT)
            ++import_count;
    }

    report("Eleven library-local ABS64 relocations",
        local_count == 11
    );

    report("Twenty-four transitive import relocations",
        import_count == 24
    );

    uint8_t data[LIBRARIES][32];
    uint8_t before[LIBRARIES][32];
    uint8_t expected[LIBRARIES][32];

    ueec_patch_buffer buffers[LIBRARIES];

    memset(data, 0xa5, sizeof(data));

    bool buffer_ready = true;

    for (size_t i = 0; i < LIBRARIES; ++i) {

        const fixture *f =
            i == 0 ? &app : &chain[i - 1];

        uint16_t section = i == 0 ? 2 : 3;

        size_t size = i == 0 ? 16 : 24;

        const ueec_reader_section *s =
            &f->package.sections[section];

        if (!s->payload ||
            s->header.data_size != size) {

            buffer_ready = false;
            break;
        }

        memcpy(data[i] + 4, s->payload, size);

        buffers[i] = (ueec_patch_buffer) {
            .consumer_id = (ueec_registry_id)i,
            .local_section = section,
            .global_section =
                f->package.global_sections[section],
            .address = base(i) + 0x2000,
            .data = data[i] + 4,
            .size = size
        };
    }

    report("Initialize independent destination buffers",
        buffer_ready
    );

    if (!buffer_ready) {
        ueec_patch_plan_destroy(&plan);
        return 1;
    }

    memcpy(before, data, sizeof(data));
    memcpy(expected, data, sizeof(data));

    for (size_t i = 0; i < LIBRARIES; ++i) {

        uint8_t *p = expected[i] + 4;

        if (i != 0)
            put_le(&p, base(i) + 0x1002, 8);

        put_le(&p, base(i + 1), 8);
        put_le(&p, base(i + 1) + 16, 8);
    }

    report("Missing final buffer preserves all destinations",
        prepared &&
        ueec_patch_apply(
            &plan, buffers, LIBRARIES - 1
        ) == UEEC_APPLY_MISSING_BUFFER &&
        memcmp(before, data, sizeof(data)) == 0
    );

    report("Apply complete twelve-library patch plan",
        prepared &&
        ueec_patch_apply(
            &plan, buffers, LIBRARIES
        ) == UEEC_APPLY_OK
    );

    report("Independent byte comparison across all modules",
        memcmp(data, expected, sizeof(data)) == 0
    );

    report("Deterministic complete plan reapplication",
        ueec_patch_apply(
            &plan, buffers, LIBRARIES
        ) == UEEC_APPLY_OK &&
        memcmp(data, expected, sizeof(data)) == 0
    );

    ueec_patch_plan_destroy(&plan);

    ueec_registry incomplete = registry;

    --incomplete.count;

    report("Missing final library rejected",
        reject(
            &incomplete, &app,
            maps, LIBRARIES,
            UEEC_ENGINE_BINDING_ERROR
        )
    );

    ueec_address_map changed[LIBRARIES + 1];

    memcpy(changed, maps, sizeof(changed));

    changed[LIBRARIES].present[1] = false;

    report("Missing final provider address rejected",
        reject(
            &registry, &app,
            changed, LIBRARIES + 1,
            UEEC_ENGINE_MISSING_ADDRESS
        )
    );

    memcpy(changed, maps, sizeof(changed));

    changed[LIBRARIES].addresses[1] =
        base(1) + 0x1000;

    report("Transitive section address conflict rejected",
        reject(
            &registry, &app,
            changed, LIBRARIES + 1,
            UEEC_ENGINE_ADDRESS_OVERLAP
        )
    );

    fixture cyclic;

    ueec_registry cycle_registry = {0};
    ueec_registry_id cycle_id = 0;

    bool cycle_ready =
        make_bridge(
            &math, &mixed, "math", &cyclic
        ) &&
        ueec_registry_add(
            &cycle_registry,
            (const uint8_t *)"math", 4,
            &cyclic.package, &cycle_id
        ) == UEEC_REGISTRY_OK &&
        cycle_id == 1 &&
        ueec_address_map_init(
            &changed[1], &cyclic.package
        ) == UEEC_ADDRESS_OK;

    report("Cyclic library fixture generated", cycle_ready);

    report("Dependency cycle rejected by integrated engine",
        cycle_ready &&
        reject(
            &cycle_registry, &app,
            changed, 2,
            UEEC_ENGINE_BINDING_ERROR
        )
    );

    bool preserved =
        memcmp(app.data, app.original, app.size) == 0 &&
        memcmp(math.data, math.original, math.size) == 0 &&
        memcmp(mixed.data, mixed.original, mixed.size) == 0;

    for (size_t i = 0; i < LIBRARIES - 1; ++i) {

        preserved = preserved &&
            memcmp(
                chain[i].data,
                chain[i].original,
                chain[i].size
            ) == 0;
    }

    report("All original and generated containers unchanged",
        preserved
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

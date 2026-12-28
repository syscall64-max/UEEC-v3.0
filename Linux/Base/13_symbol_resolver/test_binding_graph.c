#include "ueec_binding_plan.h"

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
    printf("%-48s %s\n",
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

static bool binding_matches(
    const ueec_symbol_binding *binding,
    ueec_registry_id consumer,
    uint16_t destination,
    uint64_t offset,
    ueec_registry_id provider,
    uint64_t symbol_offset
)
{
    return binding->consumer_id == consumer &&
           binding->destination_local_section ==
               destination &&
           binding->destination_global_section ==
               destination &&
           binding->destination_offset == offset &&
           binding->provider_id == provider &&
           binding->symbol.local_section == 1 &&
           binding->symbol.global_section == 1 &&
           binding->symbol.section_type ==
               UEEC_SECTION_CODE &&
           binding->symbol.offset == symbol_offset;
}

static bool empty_plan(
    const ueec_binding_plan *plan
)
{
    return plan->count == 0 &&
           plan->bindings == NULL &&
           plan->order.count == 0;
}

static bool make_missing_symbol(
    const fixture *base,
    fixture *result
)
{
    result->size = base->size;

    memcpy(
        result->data,
        base->data,
        base->size
    );

    size_t matches = 0;

    for (size_t i = 1;
         i < base->package.section_count;
         ++i) {

        const ueec_reader_section *section =
            &base->package.sections[i];

        if (section->header.type != UEEC_SECTION_IMPORT)
            continue;

        size_t start = section->file_offset;

        size_t size =
            (size_t)section->header.data_size;

        if (start > result->size ||
            size > result->size - start)
            return false;

        for (size_t j = 0; j + 8 <= size; ++j) {

            if (memcmp(
                    result->data + start + j,
                    "multiply", 8
                ) == 0) {

                memcpy(
                    result->data + start + j,
                    "subtract", 8
                );

                ++matches;
            }
        }
    }

    return matches == 1 &&
           parse_fixture(result);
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

/*
 * Construct an independent test container using:
 *
 * libmath: CODE and EXPORT
 * app:     INIT_DATA and IMPORT
 */
static bool make_bridge(
    const fixture *math,
    const fixture *app,
    const char *dependency,
    fixture *result
)
{
    if (strlen(dependency) != 4)
        return false;

    const ueec_reader_section *parts[] = {
        find_section(math, UEEC_SECTION_CODE),
        find_section(app, UEEC_SECTION_INIT_DATA),
        find_section(math, UEEC_SECTION_EXPORT),
        find_section(app, UEEC_SECTION_IMPORT)
    };

    const uint16_t types[] = {
        UEEC_SECTION_CODE,
        UEEC_SECTION_INIT_DATA,
        UEEC_SECTION_EXPORT,
        UEEC_SECTION_IMPORT
    };

    size_t metadata_size = 77;
    size_t total = metadata_size;

    for (size_t i = 0; i < 4; ++i) {

        if (!parts[i] ||
            !parts[i]->payload ||
            parts[i]->header.data_size >
                sizeof(result->data) - total)
            return false;

        total += (size_t)parts[i]->header.data_size;
    }

    const uint8_t *imports = parts[3]->payload;

    if (parts[3]->header.data_size < 12 ||
        imports[6] != 4 ||
        imports[7] != 0 ||
        memcmp(imports + 8, "math", 4) != 0)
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
        (UINT64_C(4) << 42);

    put_le(&cursor, package, 6);

    for (size_t i = 1; i <= 4; ++i) {

        put_le(&cursor, 0, 2);
        put_le(&cursor, i, 4);
    }

    put_le(&cursor, UEEC_SECTION_HEADER, 2);
    put_le(&cursor, metadata_size, 2);
    put_le(&cursor, metadata_size, 2);

    for (size_t i = 0; i < 4; ++i) {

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

    for (size_t i = 0; i < 4; ++i) {

        size_t size =
            (size_t)parts[i]->header.data_size;

        memcpy(cursor, parts[i]->payload, size);

        if (i == 3)
            memcpy(cursor + 8, dependency, 4);

        cursor += size;
    }

    result->size = total;

    return (size_t)(cursor - result->data) == total &&
           parse_fixture(result);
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
               &f->package,
               &id
           ) == UEEC_REGISTRY_OK &&
           id == expected;
}

int main(void)
{
    fixture math;
    fixture app;

    if (!read_fixture(
            "../11_elf_to_ueec/libmath.ueec", &math
        ) ||
        !read_fixture(
            "../11_elf_to_ueec/app.ueec", &app
        )) {

        fprintf(stderr, "Fixture loading failed\n");
        return 1;
    }

    fixture bridge;
    fixture cyclic;

    bool generated =
        make_bridge(&math, &app, "leaf", &bridge) &&
        make_bridge(&math, &app, "math", &cyclic);

    report("Generated bridge containers validate",
        generated
    );

    if (!generated)
        return 1;

    ueec_registry registry = {0};
    ueec_binding_plan plan = {0};

    report("Register bridge and leaf libraries",
        register_library(
            &registry, "math", &bridge
        ) &&
        register_library(
            &registry, "leaf", &math
        )
    );

    report("Complete transitive binding plan",
        ueec_binding_plan_build(
            &registry, &app.package, &plan
        ) == UEEC_BINDING_OK &&
        plan.count == 4 &&
        plan.bindings != NULL
    );

    report("Dependency-first order",
        plan.order.count == 2 &&
        plan.order.ids[0] == 2 &&
        plan.order.ids[1] == 1
    );

    report("Bridge imports resolved",
        plan.count == 4 &&
        binding_matches(
            &plan.bindings[0], 1, 2, 0, 2, 0
        ) &&
        binding_matches(
            &plan.bindings[1], 1, 2, 8, 2, 16
        )
    );

    report("Root imports resolved through bridge",
        plan.count == 4 &&
        binding_matches(
            &plan.bindings[2], 0, 2, 0, 1, 0
        ) &&
        binding_matches(
            &plan.bindings[3], 0, 2, 8, 1, 16
        )
    );

    ueec_binding_plan_destroy(&plan);

    fixture missing;

    bool missing_ok = make_missing_symbol(
        &app, &missing
    );

    report("Missing root symbol fixture validates",
        missing_ok
    );

    report("Transitive plan rollback on root failure",
        missing_ok &&
        ueec_binding_plan_build(
            &registry, &missing.package, &plan
        ) == UEEC_BINDING_MISSING_SYMBOL &&
        empty_plan(&plan)
    );

    registry = (ueec_registry){0};

    report("Missing transitive provider rejected",
        register_library(
            &registry, "math", &bridge
        ) &&
        ueec_binding_plan_build(
            &registry, &app.package, &plan
        ) == UEEC_BINDING_MISSING_LIBRARY &&
        empty_plan(&plan)
    );

    registry = (ueec_registry){0};

    report("Self dependency rejected",
        register_library(
            &registry, "math", &cyclic
        ) &&
        ueec_binding_plan_build(
            &registry, &app.package, &plan
        ) == UEEC_BINDING_CYCLE &&
        empty_plan(&plan)
    );

    registry = (ueec_registry){0};

    report("Two-library cycle rejected",
        register_library(
            &registry, "math", &bridge
        ) &&
        register_library(
            &registry, "leaf", &cyclic
        ) &&
        ueec_binding_plan_build(
            &registry, &app.package, &plan
        ) == UEEC_BINDING_CYCLE &&
        empty_plan(&plan)
    );

    registry = (ueec_registry){0};

    report("Unused unresolved library ignored",
        register_library(
            &registry, "math", &math
        ) &&
        register_library(
            &registry, "dead", &bridge
        ) &&
        ueec_binding_plan_build(
            &registry, &app.package, &plan
        ) == UEEC_BINDING_OK &&
        plan.count == 2 &&
        plan.order.count == 1
    );

    ueec_binding_plan_destroy(&plan);

    /*
     * Force binding array growth beyond its
     * initial capacity of sixteen entries.
     */

    enum { CHAIN_LIBRARIES = 12 };

    fixture chain[CHAIN_LIBRARIES - 1];

    char names[CHAIN_LIBRARIES][5];

    memcpy(names[0], "math", 5);

    bool chain_ok = true;

    registry = (ueec_registry){0};

    for (size_t i = 1; i < CHAIN_LIBRARIES; ++i) {

        if (snprintf(
                names[i], sizeof(names[i]),
                "L%03zu", i
            ) != 4)
            chain_ok = false;
    }

    for (size_t i = 0;
         chain_ok && i < CHAIN_LIBRARIES - 1;
         ++i) {

        chain_ok =
            make_bridge(
                &math, &app, names[i + 1], &chain[i]
            ) &&
            register_library(
                &registry, names[i], &chain[i]
            );
    }

    chain_ok = chain_ok &&
        register_library(
            &registry,
            names[CHAIN_LIBRARIES - 1],
            &math
        );

    report("Register twelve-library chain",
        chain_ok
    );

    bool built = chain_ok &&
        ueec_binding_plan_build(
            &registry, &app.package, &plan
        ) == UEEC_BINDING_OK;

    report("Binding array grows beyond 16 entries",
        built &&
        plan.count == 24 &&
        plan.order.count == CHAIN_LIBRARIES
    );

    bool ordered = built &&
        plan.order.count == CHAIN_LIBRARIES;

    for (size_t i = 0;
         ordered && i < CHAIN_LIBRARIES;
         ++i) {

        ordered =
            plan.order.ids[i] ==
            CHAIN_LIBRARIES - i;
    }

    report("Complete chain dependency order",
        ordered
    );

    bool all_bindings =
        built && plan.count == 24;

    for (size_t i = 0;
         all_bindings && i < CHAIN_LIBRARIES;
         ++i) {

        ueec_registry_id consumer =
            (ueec_registry_id)(
                CHAIN_LIBRARIES - i - 1
            );

        ueec_registry_id provider =
            (ueec_registry_id)(consumer + 1);

        all_bindings =
            binding_matches(
                &plan.bindings[2 * i],
                consumer, 2, 0, provider, 0
            ) &&
            binding_matches(
                &plan.bindings[2 * i + 1],
                consumer, 2, 8, provider, 16
            );
    }

    report("All 24 chain bindings correct",
        all_bindings
    );

    ueec_binding_plan_destroy(&plan);

    report("Complete graph plan destroyed",
        empty_plan(&plan)
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

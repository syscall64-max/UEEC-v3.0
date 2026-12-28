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

int main(void)
{
    fixture math;
    fixture app;
    fixture mixed;
    fixture exit_program;

    if (!read_fixture(
            "../11_elf_to_ueec/libmath.ueec", &math
        ) ||
        !read_fixture(
            "../11_elf_to_ueec/app.ueec", &app
        ) ||
        !read_fixture(
            "../11_elf_to_ueec/mixed.ueec", &mixed
        ) ||
        !read_fixture(
            "../11_elf_to_ueec/exit.ueec", &exit_program
        )) {

        fprintf(stderr, "Fixture validation failed\n");
        return 1;
    }

    ueec_registry registry = {0};
    ueec_binding_plan plan = {0};

    ueec_registry_id id;

    report("Register actual provider library",
        ueec_registry_add(
            &registry,
            (const uint8_t *)"math", 4,
            &math.package, &id
        ) == UEEC_REGISTRY_OK &&
        id == 1
    );

    report("Build application binding plan",
        ueec_binding_plan_build(
            &registry, &app.package, &plan
        ) == UEEC_BINDING_OK &&
        plan.count == 2 &&
        plan.bindings != NULL &&
        plan.order.count == 1 &&
        plan.order.ids[0] == 1
    );

    report("Application add binding",
        plan.count == 2 &&
        binding_matches(
            &plan.bindings[0],
            0, 2, 0, 1, 0
        )
    );

    report("Application multiply binding",
        plan.count == 2 &&
        binding_matches(
            &plan.bindings[1],
            0, 2, 8, 1, 16
        )
    );

    ueec_symbol_binding *previous = plan.bindings;

    report("Nonempty output plan rejected",
        ueec_binding_plan_build(
            &registry, &app.package, &plan
        ) == UEEC_BINDING_INVALID_ARGUMENT &&
        plan.bindings == previous &&
        plan.count == 2
    );

    ueec_binding_plan_destroy(&plan);

    report("Plan destruction resets state",
        empty_plan(&plan)
    );

    report("Build mixed binding plan",
        ueec_binding_plan_build(
            &registry, &mixed.package, &plan
        ) == UEEC_BINDING_OK &&
        plan.count == 2 &&
        plan.order.count == 1
    );

    report("Mixed add binding",
        plan.count == 2 &&
        binding_matches(
            &plan.bindings[0],
            0, 3, 8, 1, 0
        )
    );

    report("Mixed multiply binding",
        plan.count == 2 &&
        binding_matches(
            &plan.bindings[1],
            0, 3, 16, 1, 16
        )
    );

    ueec_binding_plan_destroy(&plan);

    ueec_registry empty = {0};

    report("Program without imports",
        ueec_binding_plan_build(
            &empty,
            &exit_program.package,
            &plan
        ) == UEEC_BINDING_OK &&
        empty_plan(&plan)
    );

    report("Missing library rejected",
        ueec_binding_plan_build(
            &empty,
            &app.package,
            &plan
        ) == UEEC_BINDING_MISSING_LIBRARY &&
        empty_plan(&plan)
    );

    fixture missing;

    bool generated =
        make_missing_symbol(&app, &missing);

    report("Missing-symbol fixture structurally valid",
        generated
    );

    if (!generated)
        return 1;

    report("Partial binding plan rolled back",
        ueec_binding_plan_build(
            &registry,
            &missing.package,
            &plan
        ) == UEEC_BINDING_MISSING_SYMBOL &&
        empty_plan(&plan)
    );

    ueec_package_view unsupported = app.package;

    unsupported.package.machine = 0;

    report("Unsupported target rejected",
        ueec_binding_plan_build(
            &registry,
            &unsupported,
            &plan
        ) == UEEC_BINDING_INVALID_METADATA &&
        empty_plan(&plan)
    );

    report("NULL registry rejected",
        ueec_binding_plan_build(
            NULL, &app.package, &plan
        ) == UEEC_BINDING_INVALID_ARGUMENT
    );

    report("NULL root rejected",
        ueec_binding_plan_build(
            &registry, NULL, &plan
        ) == UEEC_BINDING_INVALID_ARGUMENT
    );

    report("NULL plan rejected",
        ueec_binding_plan_build(
            &registry, &app.package, NULL
        ) == UEEC_BINDING_INVALID_ARGUMENT
    );

    report("Plan reusable after failed resolution",
        ueec_binding_plan_build(
            &registry, &app.package, &plan
        ) == UEEC_BINDING_OK &&
        plan.count == 2
    );

    ueec_binding_plan_destroy(&plan);
    ueec_binding_plan_destroy(&plan);

    report("Repeated destruction is safe",
        empty_plan(&plan)
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

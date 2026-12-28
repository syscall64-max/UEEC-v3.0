#include "ueec_dependency_build.h"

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

/*
 * Create a test library from the existing app container.
 * Only an in-memory copy is modified.
 *
 * The replacement dependency name is four bytes long.
 */
static bool make_library(
    const fixture *base,
    const char *dependency,
    fixture *result
)
{
    if (strlen(dependency) != 4 ||
        base->package.endian != UEEC_ENDIAN_LITTLE ||
        base->size <= 10)
        return false;

    for (size_t i = 1;
         i < base->package.section_count;
         ++i) {

        const ueec_reader_section *section =
            &base->package.sections[i];

        if (section->header.type != UEEC_SECTION_IMPORT)
            continue;

        size_t offset = section->file_offset;

        if (offset > base->size ||
            base->size - offset < 12 ||
            section->header.data_size < 12)
            return false;

        if (base->data[offset + 6] != 4 ||
            base->data[offset + 7] != 0 ||
            memcmp(
                base->data + offset + 8,
                "math", 4
            ) != 0)
            return false;

        result->size = base->size;

        memcpy(
            result->data,
            base->data,
            base->size
        );

        /* Clear program flag; enable library flag. */

        result->data[10] = (uint8_t)(
            (result->data[10] & ~0x08u) | 0x10u
        );

        memcpy(
            result->data + offset + 8,
            dependency,
            4
        );

        return parse_fixture(result) &&
               result->package.package.library &&
               !result->package.package.program;
    }

    return false;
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

static bool reject(
    const ueec_registry *registry,
    const ueec_package_view *root,
    ueec_dependency_status expected
)
{
    ueec_dependency_graph graph;
    ueec_dependency_order order;

    memset(&graph, 0x55, sizeof(graph));
    memset(&order, 0x55, sizeof(order));

    uint8_t graph_before[sizeof(graph)];
    uint8_t order_before[sizeof(order)];

    memcpy(graph_before, &graph, sizeof(graph));
    memcpy(order_before, &order, sizeof(order));

    return ueec_dependency_build(
               registry, root, &graph, &order
           ) == expected &&
           memcmp(
               graph_before, &graph, sizeof(graph)
           ) == 0 &&
           memcmp(
               order_before, &order, sizeof(order)
           ) == 0;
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

    ueec_dependency_graph graph;
    ueec_dependency_order order;

    ueec_registry registry = {0};

    report("Register actual provider library",
        register_library(&registry, "math", &math)
    );

    report("Build graph from app IMPORT",
        ueec_dependency_build(
            &registry, &app.package, &graph, &order
        ) == UEEC_DEPENDENCY_OK &&
        graph.library_count == 1 &&
        graph.edges[0][1] == 1 &&
        order.count == 1 &&
        order.ids[0] == 1
    );

    report("Build graph from mixed IMPORT",
        ueec_dependency_build(
            &registry, &mixed.package, &graph, &order
        ) == UEEC_DEPENDENCY_OK &&
        graph.edges[0][1] == 1 &&
        order.count == 1 &&
        order.ids[0] == 1
    );

    report("Unused alias does not enter order",
        register_library(
            &registry, "unused", &math
        ) &&
        ueec_dependency_build(
            &registry, &app.package, &graph, &order
        ) == UEEC_DEPENDENCY_OK &&
        graph.library_count == 2 &&
        graph.edges[0][1] == 1 &&
        graph.edges[0][2] == 0 &&
        order.count == 1 &&
        order.ids[0] == 1
    );

    ueec_registry empty = {0};

    report("Program without dependencies",
        ueec_dependency_build(
            &empty,
            &exit_program.package,
            &graph, &order
        ) == UEEC_DEPENDENCY_OK &&
        order.count == 0
    );

    report("Missing direct dependency rejected",
        reject(
            &empty, &app.package,
            UEEC_DEPENDENCY_MISSING_LIBRARY
        )
    );

    fixture imports_leaf;
    fixture imports_math;

    bool generated =
        make_library(&app, "leaf", &imports_leaf) &&
        make_library(&app, "math", &imports_math);

    report("Generated containers validate", generated);

    if (!generated)
        return 1;

    registry = (ueec_registry){0};

    report("Register transitive provider libraries",
        register_library(
            &registry, "math", &imports_leaf
        ) &&
        register_library(
            &registry, "leaf", &math
        )
    );

    report("Discover transitive dependency",
        ueec_dependency_build(
            &registry,
            &app.package,
            &graph, &order
        ) == UEEC_DEPENDENCY_OK &&
        graph.edges[0][1] == 1 &&
        graph.edges[1][2] == 1 &&
        order.count == 2 &&
        order.ids[0] == 2 &&
        order.ids[1] == 1
    );

    registry = (ueec_registry){0};

    report("Missing transitive dependency rejected",
        register_library(
            &registry, "math", &imports_leaf
        ) &&
        reject(
            &registry, &app.package,
            UEEC_DEPENDENCY_MISSING_LIBRARY
        )
    );

    registry = (ueec_registry){0};

    report("Self-dependency from IMPORT rejected",
        register_library(
            &registry, "math", &imports_math
        ) &&
        reject(
            &registry, &app.package,
            UEEC_DEPENDENCY_CYCLE
        )
    );

    registry = (ueec_registry){0};

    report("Two-library IMPORT cycle rejected",
        register_library(
            &registry, "math", &imports_leaf
        ) &&
        register_library(
            &registry, "leaf", &imports_math
        ) &&
        reject(
            &registry, &app.package,
            UEEC_DEPENDENCY_CYCLE
        )
    );

    registry = (ueec_registry){0};

    report("Unreachable missing dependency ignored",
        register_library(
            &registry, "math", &math
        ) &&
        register_library(
            &registry, "dead", &imports_leaf
        ) &&
        ueec_dependency_build(
            &registry,
            &app.package,
            &graph, &order
        ) == UEEC_DEPENDENCY_OK &&
        order.count == 1 &&
        order.ids[0] == 1 &&
        graph.edges[2][1] == 0 &&
        graph.edges[2][2] == 0
    );

    ueec_package_view unsupported = app.package;

    unsupported.package.machine = 0;

    report("Unsupported root metadata rejected",
        reject(
            &registry, &unsupported,
            UEEC_DEPENDENCY_INVALID_METADATA
        )
    );

    report("NULL registry rejected",
        reject(
            NULL, &app.package,
            UEEC_DEPENDENCY_INVALID_ARGUMENT
        )
    );

    report("NULL root rejected",
        reject(
            &registry, NULL,
            UEEC_DEPENDENCY_INVALID_ARGUMENT
        )
    );

    report("NULL graph output rejected",
        ueec_dependency_build(
            &registry,
            &app.package,
            NULL, &order
        ) == UEEC_DEPENDENCY_INVALID_ARGUMENT
    );

    report("NULL order output rejected",
        ueec_dependency_build(
            &registry,
            &app.package,
            &graph, NULL
        ) == UEEC_DEPENDENCY_INVALID_ARGUMENT
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

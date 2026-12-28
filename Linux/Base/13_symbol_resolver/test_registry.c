#include "ueec_registry.h"

#include <stdio.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-45s %s\n",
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

    if (!ok)
        return false;

    ueec_reader_view container;

    return ueec_read_container(
               data, size, &container
           ) == UEEC_WIRE_OK &&
           ueec_meta_read_package(
               &container, 0, package
           ) == UEEC_WIRE_OK;
}

int main(void)
{
    uint8_t library_data[256];
    uint8_t program_data[256];

    ueec_package_view library;
    ueec_package_view program;

    if (!read_package(
            "../11_elf_to_ueec/libmath.ueec",
            library_data, sizeof(library_data),
            &library
        ) ||
        !read_package(
            "../11_elf_to_ueec/app.ueec",
            program_data, sizeof(program_data),
            &program
        )) {

        fprintf(stderr, "Fixture loading failed\n");
        return 1;
    }

    ueec_registry registry = {0};

    const uint8_t math[] = "math";
    const uint8_t alias[] = "libmath";
    const uint8_t missing[] = "missing";
    const uint8_t invalid[] = {'a', 0, 'b'};

    ueec_registry_id id = 0;

    const ueec_package_view *found = NULL;

    report("Empty registry",
        registry.count == 0
    );

    report("Lookup in empty registry",
        ueec_registry_find(
            &registry, math, 4, &id
        ) == UEEC_REGISTRY_NOT_FOUND &&
        id == 0
    );

    report("Register actual UEEC library",
        ueec_registry_add(
            &registry, math, 4, &library, &id
        ) == UEEC_REGISTRY_OK &&
        id == 1 &&
        registry.count == 1
    );

    report("Find registered library",
        ueec_registry_find(
            &registry, math, 4, &id
        ) == UEEC_REGISTRY_OK &&
        id == 1
    );

    report("Get library by identifier",
        ueec_registry_get(
            &registry, 1, &found
        ) == UEEC_REGISTRY_OK &&
        found == &library
    );

    id = 777;

    report("Duplicate registration rejected",
        ueec_registry_add(
            &registry, math, 4, &library, &id
        ) == UEEC_REGISTRY_DUPLICATE_NAME &&
        registry.count == 1 &&
        id == 777
    );

    report("Explicit library alias",
        ueec_registry_add(
            &registry, alias, 7, &library, &id
        ) == UEEC_REGISTRY_OK &&
        id == 2 &&
        registry.count == 2
    );

    report("Alias lookup",
        ueec_registry_find(
            &registry, alias, 7, &id
        ) == UEEC_REGISTRY_OK &&
        id == 2
    );

    report("Case-sensitive lookup",
        ueec_registry_find(
            &registry,
            (const uint8_t *)"Math", 4, &id
        ) == UEEC_REGISTRY_NOT_FOUND
    );

    report("Prefix is not an exact match",
        ueec_registry_find(
            &registry, math, 3, &id
        ) == UEEC_REGISTRY_NOT_FOUND
    );

    id = 777;

    report("Missing library preserves output",
        ueec_registry_find(
            &registry, missing, 7, &id
        ) == UEEC_REGISTRY_NOT_FOUND &&
        id == 777
    );

    report("Program registration rejected",
        ueec_registry_add(
            &registry, missing, 7, &program, &id
        ) == UEEC_REGISTRY_NOT_LIBRARY &&
        registry.count == 2 &&
        id == 777
    );

    ueec_package_view unsupported = library;

    unsupported.package.machine = 0;

    report("Unsupported metadata profile rejected",
        ueec_registry_add(
            &registry, missing, 7,
            &unsupported, &id
        ) == UEEC_REGISTRY_INVALID_METADATA &&
        registry.count == 2 &&
        id == 777
    );

    report("Empty registration name rejected",
        ueec_registry_add(
            &registry, math, 0, &library, &id
        ) == UEEC_REGISTRY_INVALID_NAME
    );

    report("Embedded NUL rejected",
        ueec_registry_add(
            &registry, invalid, sizeof(invalid),
            &library, &id
        ) == UEEC_REGISTRY_INVALID_NAME
    );

    report("Excessive name length rejected",
        ueec_registry_add(
            &registry, math, (size_t)UINT16_MAX + 1,
            &library, &id
        ) == UEEC_REGISTRY_INVALID_NAME
    );

    report("NULL library rejected",
        ueec_registry_add(
            &registry, missing, 7, NULL, &id
        ) == UEEC_REGISTRY_INVALID_ARGUMENT
    );

    report("NULL registry rejected",
        ueec_registry_find(
            NULL, math, 4, &id
        ) == UEEC_REGISTRY_INVALID_ARGUMENT
    );

    report("NULL output rejected",
        ueec_registry_find(
            &registry, math, 4, NULL
        ) == UEEC_REGISTRY_INVALID_ARGUMENT
    );

    found = &program;

    report("Zero identifier rejected",
        ueec_registry_get(
            &registry, 0, &found
        ) == UEEC_REGISTRY_NOT_FOUND &&
        found == &program
    );

    report("Unknown identifier rejected",
        ueec_registry_get(
            &registry, 3, &found
        ) == UEEC_REGISTRY_NOT_FOUND &&
        found == &program
    );

    ueec_registry full = {0};

    char names[UEEC_REGISTRY_CAPACITY][8];

    bool capacity_ok = true;

    for (size_t i = 0;
         i < UEEC_REGISTRY_CAPACITY;
         ++i) {

        int length = snprintf(
            names[i], sizeof(names[i]),
            "L%03zu", i
        );

        if (length != 4 ||
            ueec_registry_add(
                &full,
                (const uint8_t *)names[i],
                (size_t)length,
                &library, &id
            ) != UEEC_REGISTRY_OK ||
            id != i + 1) {

            capacity_ok = false;
            break;
        }
    }

    report("Register 128 library aliases",
        capacity_ok &&
        full.count == UEEC_REGISTRY_CAPACITY
    );

    report("Last registry entry accessible",
        ueec_registry_get(
            &full, UEEC_REGISTRY_CAPACITY,
            &found
        ) == UEEC_REGISTRY_OK &&
        found == &library
    );

    id = 777;

    report("Registry capacity enforced",
        ueec_registry_add(
            &full, missing, 7, &library, &id
        ) == UEEC_REGISTRY_FULL &&
        full.count == UEEC_REGISTRY_CAPACITY &&
        id == 777
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

#include "ueec_binding_plan.h"

#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>

typedef struct {
    uint8_t *data;
    ueec_package_view package;
} loaded_package;

static bool load_package(
    const char *path,
    loaded_package *result
)
{
    FILE *file = fopen(path, "rb");

    if (!file)
        return false;

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return false;
    }

    long end = ftell(file);

    if (end <= 0 ||
        (uintmax_t)end > SIZE_MAX ||
        fseek(file, 0, SEEK_SET) != 0) {

        fclose(file);
        return false;
    }

    size_t size = (size_t)end;

    uint8_t *data = malloc(size);

    if (!data) {
        fclose(file);
        return false;
    }

    bool ok =
        fread(data, 1, size, file) == size &&
        fgetc(file) == EOF &&
        !ferror(file);

    fclose(file);

    ueec_reader_view container;
    ueec_package_view package;

    if (!ok ||
        ueec_read_container(
            data, size, &container
        ) != UEEC_WIRE_OK ||
        container.metadata.header.packages != 1 ||
        ueec_meta_read_package(
            &container, 0, &package
        ) != UEEC_WIRE_OK) {

        free(data);
        return false;
    }

    result->data = data;
    result->package = package;

    return true;
}

static const char *status_string(
    ueec_binding_status status
)
{
    switch (status) {

    case UEEC_BINDING_OK:
        return "OK";

    case UEEC_BINDING_INVALID_ARGUMENT:
        return "Invalid argument";

    case UEEC_BINDING_INVALID_METADATA:
        return "Invalid or unsupported metadata";

    case UEEC_BINDING_MISSING_LIBRARY:
        return "Missing library";

    case UEEC_BINDING_MISSING_SYMBOL:
        return "Missing symbol";

    case UEEC_BINDING_CYCLE:
        return "Dependency cycle";

    case UEEC_BINDING_UNSUPPORTED_ORDINAL:
        return "Unsupported ordinal resolution";

    case UEEC_BINDING_AMBIGUOUS_SYMBOL:
        return "Ambiguous symbol";

    case UEEC_BINDING_OUT_OF_MEMORY:
        return "Out of memory";

    case UEEC_BINDING_OVERFLOW:
        return "Size overflow";

    default:
        return "Unknown error";
    }
}

static void print_name(const char *name)
{
    const unsigned char *p =
        (const unsigned char *)name;

    while (*p) {

        if (*p >= 32 && *p <= 126 && *p != '\\')
            putchar(*p);
        else
            printf("\\x%02x", (unsigned)*p);

        ++p;
    }
}

int main(int argc, char **argv)
{
    if (argc < 2 ||
        (argc - 2) % 2 != 0 ||
        (size_t)(argc - 2) / 2 >
            UEEC_REGISTRY_CAPACITY) {

        fprintf(
            stderr,
            "Usage: %s <root.ueec> "
            "[<library-name> <library.ueec>]...\n",
            argv[0]
        );

        return 2;
    }

    size_t count = (size_t)(argc - 2) / 2;

    loaded_package root = {0};

    loaded_package *libraries =
        calloc(count ? count : 1, sizeof(*libraries));

    if (!libraries) {

        fprintf(
            stderr,
            "UEEC resolver error: Out of memory\n"
        );

        return 1;
    }

    ueec_registry registry = {0};
    ueec_binding_plan plan = {0};

    int result = 1;

    if (!load_package(argv[1], &root)) {

        fprintf(
            stderr,
            "UEEC resolver error: Invalid root "
            "single-package container\n"
        );

        goto done;
    }

    for (size_t i = 0; i < count; ++i) {

        const char *name = argv[2 + 2 * i];
        const char *path = argv[3 + 2 * i];

        if (!load_package(path, &libraries[i])) {

            fprintf(
                stderr,
                "UEEC resolver error: Invalid "
                "library container %zu\n",
                i + 1
            );

            goto done;
        }

        size_t length = 0;

        while (name[length])
            ++length;

        ueec_registry_id id;

        if (ueec_registry_add(
                &registry,
                (const uint8_t *)name,
                length,
                &libraries[i].package,
                &id
            ) != UEEC_REGISTRY_OK) {

            fprintf(
                stderr,
                "UEEC resolver error: Library "
                "registration failed at %zu\n",
                i + 1
            );

            goto done;
        }
    }

    ueec_binding_status status =
        ueec_binding_plan_build(
            &registry,
            &root.package,
            &plan
        );

    if (status != UEEC_BINDING_OK) {

        fprintf(
            stderr,
            "UEEC resolver error: %s\n",
            status_string(status)
        );

        goto done;
    }

    printf("Registered libraries: %zu\n", count);

    for (size_t i = 0; i < count; ++i) {

        printf("Library %zu: ", i + 1);

        print_name(argv[2 + 2 * i]);

        printf("\n");
    }

    printf(
        "\nReachable libraries: %zu\n",
        plan.order.count
    );

    printf("Dependency order:");

    for (size_t i = 0;
         i < plan.order.count;
         ++i)
        printf(" %u", (unsigned)plan.order.ids[i]);

    printf("\n");
    printf("Bindings: %zu\n\n", plan.count);

    for (size_t i = 0; i < plan.count; ++i) {

        const ueec_symbol_binding *binding =
            &plan.bindings[i];

        printf(
            "consumer=%u destination=%u:%" PRIu64
            " global=%" PRIu32
            " provider=%u symbol=%u:%" PRIu64
            " global=%" PRIu32
            " type=%u\n",

            (unsigned)binding->consumer_id,
            (unsigned)binding->destination_local_section,
            binding->destination_offset,
            binding->destination_global_section,
            (unsigned)binding->provider_id,
            (unsigned)binding->symbol.local_section,
            binding->symbol.offset,
            binding->symbol.global_section,
            (unsigned)binding->symbol.section_type
        );
    }

    printf("\nSymbol resolution: PASS\n");

    result = 0;

done:

    ueec_binding_plan_destroy(&plan);

    free(root.data);

    for (size_t i = 0; i < count; ++i)
        free(libraries[i].data);

    free(libraries);

    return result;
}

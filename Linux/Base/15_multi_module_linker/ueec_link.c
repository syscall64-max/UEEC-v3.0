#define _POSIX_C_SOURCE 200809L

#include "ueec_link_container.h"
#include "ueec_link_binding.h"
#include <inttypes.h>

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *input_status(
    ueec_link_input_status status
)
{
    switch (status) {

    case UEEC_LINK_INPUT_OK:
        return "OK";

    case UEEC_LINK_INPUT_INVALID_ARGUMENT:
        return "INVALID ARGUMENT";

    case UEEC_LINK_INPUT_INVALID_CONTAINER:
        return "INVALID CONTAINER";

    case UEEC_LINK_INPUT_UNSUPPORTED_PACKAGE_COUNT:
        return "UNSUPPORTED PACKAGE COUNT";

    case UEEC_LINK_INPUT_UNSUPPORTED_TARGET:
        return "UNSUPPORTED TARGET";

    case UEEC_LINK_INPUT_SHARED_SECTIONS:
        return "SHARED SECTIONS NOT SUPPORTED";

    case UEEC_LINK_INPUT_INVALID_NAME:
        return "INVALID PACKAGE NAME";

    case UEEC_LINK_INPUT_INVALID_METADATA:
        return "INVALID METADATA";

    case UEEC_LINK_INPUT_OUT_OF_MEMORY:
        return "OUT OF MEMORY";
    }

    return "UNKNOWN INPUT ERROR";
}

static const char *container_status(
    ueec_link_container_status status
)
{
    switch (status) {

    case UEEC_LINK_CONTAINER_OK:
        return "OK";

    case UEEC_LINK_CONTAINER_INVALID_ARGUMENT:
        return "INVALID ARGUMENT";

    case UEEC_LINK_CONTAINER_INVALID_INPUT:
        return "INVALID INPUT";

    case UEEC_LINK_CONTAINER_ENDIAN_MISMATCH:
        return "METADATA BYTE ORDER MISMATCH";

    case UEEC_LINK_CONTAINER_DUPLICATE_NAME:
        return "DUPLICATE PACKAGE NAME";

    case UEEC_LINK_CONTAINER_OVERFLOW:
        return "SIZE OVERFLOW";

    case UEEC_LINK_CONTAINER_OUT_OF_MEMORY:
        return "OUT OF MEMORY";

    case UEEC_LINK_CONTAINER_INVALID_OUTPUT:
        return "INVALID OUTPUT CONTAINER";
    }

    return "UNKNOWN LINK ERROR";
}

static const char *binding_status(
    ueec_link_binding_status status
)
{
    switch (status) {

    case UEEC_LINK_BINDING_OK:
        return "OK";

    case UEEC_LINK_BINDING_INVALID_ARGUMENT:
        return "INVALID ARGUMENT";

    case UEEC_LINK_BINDING_INVALID_CONTAINER:
        return "INVALID CONTAINER";

    case UEEC_LINK_BINDING_INVALID_ROOT:
        return "INVALID ROOT PACKAGE";

    case UEEC_LINK_BINDING_INVALID_METADATA:
        return "INVALID METADATA";

    case UEEC_LINK_BINDING_REGISTRY_FULL:
        return "LIBRARY REGISTRY FULL";

    case UEEC_LINK_BINDING_DUPLICATE_LIBRARY:
        return "DUPLICATE LIBRARY";

    case UEEC_LINK_BINDING_MISSING_LIBRARY:
        return "MISSING LIBRARY";

    case UEEC_LINK_BINDING_MISSING_SYMBOL:
        return "MISSING SYMBOL";

    case UEEC_LINK_BINDING_CYCLE:
        return "DEPENDENCY CYCLE";

    case UEEC_LINK_BINDING_UNSUPPORTED_ORDINAL:
        return "UNSUPPORTED ORDINAL";

    case UEEC_LINK_BINDING_AMBIGUOUS_SYMBOL:
        return "AMBIGUOUS SYMBOL";

    case UEEC_LINK_BINDING_OVERFLOW:
        return "OVERFLOW";

    case UEEC_LINK_BINDING_OUT_OF_MEMORY:
        return "OUT OF MEMORY";
    }

    return "UNKNOWN BINDING ERROR";
}

static bool parse_root(
    const char *text,
    uint16_t *result
)
{
    if (!text || !*text || !result)
        return false;

    uint32_t value = 0;

    for (size_t i = 0; text[i]; ++i) {

        if (text[i] < '0' || text[i] > '9')
            return false;

        uint32_t digit =
            (uint32_t)(text[i] - '0');

        if (value > (UINT16_MAX - digit) / 10u)
            return false;

        value = value * 10u + digit;
    }

    *result = (uint16_t)value;

    return true;
}

static uint16_t package_index(
    const ueec_link_binding *binding,
    ueec_registry_id id
)
{
    return id == UEEC_DEPENDENCY_ROOT
        ? binding->root_package_index
        : binding->library_packages[id - 1];
}

static void print_bindings(
    const ueec_link_binding *binding
)
{
    printf(
        "\nRoot package: %u\n",
        (unsigned)binding->root_package_index
    );

    printf(
        "Registered libraries: %zu\n",
        binding->library_count
    );

    printf(
        "Reachable libraries: %zu\n",
        binding->bindings.order.count
    );

    printf("Dependency package order:");

    for (size_t i = 0;
         i < binding->bindings.order.count;
         ++i) {

        printf(
            " %u",
            (unsigned)package_index(
                binding,
                binding->bindings.order.ids[i]
            )
        );
    }

    printf("\n");

    printf(
        "Bindings: %zu\n\n",
        binding->bindings.count
    );

    for (size_t i = 0;
         i < binding->bindings.count;
         ++i) {

        const ueec_symbol_binding *p =
            &binding->bindings.bindings[i];

        printf(
            "consumer=%u "
            "destination=%u:%" PRIu64 " "
            "global=%" PRIu32 " "
            "provider=%u "
            "symbol=%u:%" PRIu64 " "
            "global=%" PRIu32 "\n",

            (unsigned)package_index(
                binding, p->consumer_id
            ),

            (unsigned)p->destination_local_section,
            p->destination_offset,
            p->destination_global_section,

            (unsigned)package_index(
                binding, p->provider_id
            ),

            (unsigned)p->symbol.local_section,
            p->symbol.offset,
            p->symbol.global_section
        );
    }

    printf("\nSymbol resolution: PASS\n");
}

static void usage(const char *program)
{
    printf(
        "Usage: %s [--root INDEX] -o output.ueec input.ueec [...]\n",
        program
    );
}

static bool read_input(
    const char *path,
    uint8_t **result,
    size_t *result_size
)
{
    int fd = open(
        path,
        O_RDONLY | O_NONBLOCK | O_CLOEXEC
    );

    if (fd < 0) {

        perror(path);

        return false;
    }

    struct stat information;

    if (fstat(fd, &information) != 0) {

        perror(path);
        close(fd);

        return false;
    }

    if (!S_ISREG(information.st_mode) ||
        information.st_size <= 0 ||
        (uintmax_t)information.st_size > SIZE_MAX) {

        fprintf(
            stderr,
            "%s: invalid input file or size\n",
            path
        );

        close(fd);

        return false;
    }

    FILE *file = fdopen(fd, "rb");

    if (!file) {

        perror(path);
        close(fd);

        return false;
    }

    size_t size =
        (size_t)information.st_size;

    uint8_t *data = malloc(size);

    if (!data) {

        fprintf(
            stderr,
            "%s: out of memory\n",
            path
        );

        fclose(file);

        return false;
    }

    bool ok =
        fread(data, 1, size, file) == size &&
        fgetc(file) == EOF &&
        !ferror(file);

    if (fclose(file) != 0)
        ok = false;

    if (!ok) {

        fprintf(
            stderr,
            "%s: input read failed\n",
            path
        );

        free(data);

        return false;
    }

    *result = data;
    *result_size = size;

    return true;
}

static bool write_output(
    const char *path,
    const uint8_t *data,
    size_t size
)
{
    /*
     * Write into a temporary file first.
     *
     * Publish using link(), which fails if the
     * destination already exists.
     */

    const char suffix[] = ".tmp.XXXXXX";

    size_t length = strlen(path);

    if (length > SIZE_MAX - sizeof(suffix)) {

        fprintf(stderr, "Output path overflow\n");

        return false;
    }

    char *temporary = malloc(
        length + sizeof(suffix)
    );

    if (!temporary) {

        fprintf(stderr, "Out of memory\n");

        return false;
    }

    memcpy(
        temporary,
        path,
        length
    );

    memcpy(
        temporary + length,
        suffix,
        sizeof(suffix)
    );

    int fd = mkstemp(temporary);

    if (fd < 0) {

        perror(temporary);

        free(temporary);

        return false;
    }

    FILE *file = fdopen(fd, "wb");

    bool ok = false;

    if (!file) {

        perror(temporary);

        close(fd);

    } else {

        ok =
            fwrite(data, 1, size, file) == size &&
            fflush(file) == 0 &&
            fsync(fd) == 0;

        if (fclose(file) != 0)
            ok = false;

        if (!ok) {

            fprintf(
                stderr,
                "%s: output write failed\n",
                temporary
            );
        }
    }

    if (ok && link(temporary, path) != 0) {

        perror(path);

        ok = false;
    }

    if (unlink(temporary) != 0) {

        fprintf(
            stderr,
            "Warning: cannot remove temporary file: %s\n",
            temporary
        );
    }

    free(temporary);

    return ok;
}

int main(int argc, char **argv)
{
    if (argc == 2 &&
        strcmp(argv[1], "--help") == 0) {

        usage(argv[0]);

        return 0;
    }

    int option = 1;

    bool check_dependencies = false;

    uint16_t root_index = 0;

    if (argc >= 2 &&
        strcmp(argv[1], "--root") == 0) {

        if (argc < 3 ||
            !parse_root(argv[2], &root_index)) {

            fprintf(stderr, "Invalid root package index\n");

            return 1;
        }

        check_dependencies = true;

        option = 3;
    }

    if (argc < option + 3 ||
        strcmp(argv[option], "-o") != 0 ||
        argv[option + 1][0] == '\0') {

        usage(argv[0]);

        return 1;
    }

    const char *output_path =
        argv[option + 1];

    size_t count =
        (size_t)(argc - option - 2);

    if (count > UINT16_MAX) {

        fprintf(stderr, "Too many input packages\n");

        return 1;
    }

    ueec_link_input *inputs = calloc(
        count, sizeof(*inputs)
    );

    uint8_t **buffers = calloc(
        count, sizeof(*buffers)
    );

    ueec_link_container output = {0};
    ueec_link_binding binding = {0};

    int result = 1;

    if (!inputs || !buffers) {

        fprintf(stderr, "Out of memory\n");

        goto done;
    }

    for (size_t i = 0; i < count; ++i) {

        const char *path = argv[i + (size_t)option + 2];

        size_t size;

        if (!read_input(
                path,
                &buffers[i],
                &size
            ))
            goto done;

        ueec_link_input_status status =
            ueec_link_input_read(
                buffers[i],
                size,
                &inputs[i]
            );

        if (status != UEEC_LINK_INPUT_OK) {

            fprintf(
                stderr,
                "%s: %s\n",
                path,
                input_status(status)
            );

            goto done;
        }
    }

    ueec_link_container_status status =
        ueec_link_container_build(
            inputs,
            count,
            &output
        );

    if (status != UEEC_LINK_CONTAINER_OK) {

        fprintf(
            stderr,
            "Link failed: %s\n",
            container_status(status)
        );

        goto done;
    }

    ueec_reader_view verified;

    if (ueec_read_container(
            output.data,
            output.size,
            &verified
        ) != UEEC_WIRE_OK) {

        fprintf(
            stderr,
            "Output verification failed\n"
        );

        goto done;
    }

    if (check_dependencies) {

        ueec_link_binding_status resolved =
            ueec_link_binding_build(
                output.data,
                output.size,
                root_index,
                &binding
            );

        if (resolved != UEEC_LINK_BINDING_OK) {

            fprintf(
                stderr,
                "Binding failed: %s\n",
                binding_status(resolved)
            );

            goto done;
        }
    }

    if (!write_output(
            output_path,
            output.data,
            output.size
        ))
        goto done;

    printf(
        "Output:         %s\n",
        output_path
    );

    printf(
        "Packages:       %zu\n",
        count
    );

    printf(
        "Names:          %u\n",
        (unsigned)verified.metadata.header.names
    );

    printf(
        "Mappings:       %zu\n",
        verified.metadata.mapping_count
    );

    printf(
        "Sections:       %zu\n",
        verified.metadata.section_count
    );

    printf(
        "Byte order:     %s\n",
        verified.metadata.header.endian ==
            UEEC_ENDIAN_LITTLE
            ? "Little Endian"
            : "Big Endian"
    );

    printf(
        "Format:         %u-bit\n",
        16u << verified.metadata.header.format
    );

    printf(
        "Metadata size:  %zu\n",
        verified.metadata.layout.metadata_size
    );

    printf(
        "File size:      %zu\n",
        output.size
    );

    printf("Container construction: PASS\n");

    if (check_dependencies)
        print_bindings(&binding);
    else
        printf("Symbol resolution: NOT REQUESTED\n");

    result = 0;

done:

    ueec_link_binding_destroy(&binding);
    ueec_link_container_destroy(&output);

    if (buffers) {

        for (size_t i = 0; i < count; ++i)
            free(buffers[i]);
    }

    free(buffers);
    free(inputs);

    return result;
}

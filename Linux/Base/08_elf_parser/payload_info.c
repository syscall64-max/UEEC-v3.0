#include "elf_payload.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_FILE_SIZE (64L * 1024L * 1024L)

int main(int argc, char *argv[])
{
    if (argc < 2 || argc > 3 ||
        (argc == 3 && strcmp(argv[2], "--hex") != 0)) {
        fprintf(
            stderr,
            "Usage: %s <elf-file> [--hex]\n",
            argv[0]
        );

        return EXIT_FAILURE;
    }

    bool show_hex = argc == 3;

    FILE *file = fopen(argv[1], "rb");

    if (!file) {
        perror(argv[1]);
        return EXIT_FAILURE;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return EXIT_FAILURE;
    }

    long length = ftell(file);

    if (length <= 0 ||
        length > MAX_FILE_SIZE ||
        fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return EXIT_FAILURE;
    }

    size_t size = (size_t)length;
    uint8_t *data = malloc(size);

    if (!data) {
        fclose(file);
        return EXIT_FAILURE;
    }

    bool ok = fread(data, 1, size, file) == size;

    if (fclose(file) != 0)
        ok = false;

    if (!ok) {
        free(data);
        return EXIT_FAILURE;
    }

    ueec_elf_section_table table;

    ueec_elf_status status =
        ueec_elf_get_section_table(
            data, size, &table
        );

    if (status != UEEC_ELF_OK) {
        fprintf(stderr, "ELF error: %s\n",
                ueec_elf_status_string(status));

        free(data);
        return EXIT_FAILURE;
    }

    printf("File: %s\n", argv[1]);

    printf(
        "Section count: %" PRIu64 "\n",
        table.count
    );

    for (uint64_t index = 0;
         index < table.count;
         ++index) {

        ueec_elf_section section;
        ueec_elf_payload payload;

        status = ueec_elf_parse_section(
            data, size, index, &section
        );

        if (status == UEEC_ELF_OK) {
            status = ueec_elf_get_section_payload(
                data, size, index, &payload
            );
        }

        if (status != UEEC_ELF_OK) {
            fprintf(
                stderr,
                "Section %" PRIu64 ": %s\n",
                index,
                ueec_elf_status_string(status)
            );

            free(data);
            return EXIT_FAILURE;
        }

        printf("\nSection [%" PRIu64 "]\n", index);

        printf("  Type: %" PRIu32 "\n",
               section.type);

        printf("  Kind: %s\n",
               ueec_elf_payload_kind_string(
                   payload.kind
               ));

        printf("  File size: %zu\n",
               payload.file_size);

        printf("  Logical size: %" PRIu64 "\n",
               payload.logical_size);

        if (show_hex) {
            printf("  Payload hex: ");

            for (size_t i = 0;
                 i < payload.file_size;
                 ++i) {
                printf("%02x",
                       (unsigned)payload.data[i]);
            }

            putchar('\n');
        }
    }

    printf("\nSection payload decoding: PASS\n");

    free(data);

    return EXIT_SUCCESS;
}

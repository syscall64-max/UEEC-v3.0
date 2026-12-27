#include "elf_section.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#define MAX_FILE_SIZE (64L * 1024L * 1024L)

int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <elf-file>\n", argv[0]);
        return EXIT_FAILURE;
    }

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

    if (length <= 0 || length > MAX_FILE_SIZE ||
        fseek(file, 0, SEEK_SET) != 0) {
        fprintf(stderr, "Unsupported file size\n");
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
        ueec_elf_get_section_table(data, size, &table);

    if (status != UEEC_ELF_OK) {
        fprintf(stderr, "%s\n",
            ueec_elf_status_string(status));

        free(data);
        return EXIT_FAILURE;
    }

    printf("File: %s\n", argv[1]);

    printf("Section count: %" PRIu64 "\n",
        table.count);

    printf("Section table offset: %" PRIu64 "\n",
        table.offset);

    printf("Section entry size: %u\n",
        (unsigned)table.entry_size);

    printf("Section name index: %" PRIu64 "\n",
        table.name_table_index);

    for (uint64_t i = 0; i < table.count; ++i) {
        ueec_elf_section section;

        status = ueec_elf_parse_section(
            data, size, i, &section
        );

        if (status != UEEC_ELF_OK) {
            fprintf(stderr, "%s\n",
                ueec_elf_status_string(status));

            free(data);
            return EXIT_FAILURE;
        }

        printf("\nSection [%" PRIu64 "]\n", i);

        printf("  Name offset: %" PRIu32 "\n",
            section.name);

        printf("  Type: %" PRIu32 "\n",
            section.type);

        printf("  Flags: 0x%" PRIx64 "\n",
            section.flags);

        printf("  Address: 0x%" PRIx64 "\n",
            section.address);

        printf("  Offset: %" PRIu64 "\n",
            section.offset);

        printf("  Size: %" PRIu64 "\n",
            section.size);

        printf("  Link: %" PRIu32 "\n",
            section.link);

        printf("  Info: %" PRIu32 "\n",
            section.info);

        printf("  Alignment: %" PRIu64 "\n",
            section.alignment);

        printf("  Entry size: %" PRIu64 "\n",
            section.entry_size);
    }

    free(data);

    printf("\nSection table decoding: PASS\n");

    return EXIT_SUCCESS;
}

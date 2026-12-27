#include "elf_string.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#define MAX_FILE_SIZE (64L * 1024L * 1024L)

static void print_string(
    const ueec_elf_string_view *view
)
{
    putchar('"');

    for (size_t i = 0; i < view->length; ++i) {
        unsigned char ch =
            (unsigned char)view->data[i];

        if (ch >= 0x20 && ch <= 0x7e &&
            ch != '"' && ch != '\\')
            putchar(ch);
        else
            printf("\\x%02X", (unsigned)ch);
    }

    putchar('"');
}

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

    printf("Section count: %" PRIu64 "\n",
           table.count);

    printf("Section name table: %" PRIu64 "\n\n",
           table.name_table_index);

    for (uint64_t index = 0;
         index < table.count;
         ++index) {

        ueec_elf_string_view view;

        status = ueec_elf_get_section_name(
            data,
            size,
            index,
            &view
        );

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

        printf("Section [%" PRIu64 "]: ", index);

        print_string(&view);

        printf(" (length: %zu)\n", view.length);
    }

    printf("\nSection name decoding: PASS\n");

    free(data);

    return EXIT_SUCCESS;
}

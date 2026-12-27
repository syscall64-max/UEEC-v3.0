#include "elf_relocation.h"

#include <elf.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#define MAX_FILE_SIZE (64L * 1024L * 1024L)

static void print_name(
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

static ueec_elf_status inspect_relocations(
    const uint8_t *data,
    size_t size
)
{
    ueec_elf_section_table sections;

    ueec_elf_status status =
        ueec_elf_get_section_table(
            data, size, &sections
        );

    if (status != UEEC_ELF_OK)
        return status;

    uint64_t table_count = 0;
    uint64_t relocation_count = 0;

    for (uint64_t index = 0;
         index < sections.count;
         ++index) {

        ueec_elf_section section;

        status = ueec_elf_parse_section(
            data, size, index, &section
        );

        if (status != UEEC_ELF_OK)
            return status;

        if (section.type != SHT_REL &&
            section.type != SHT_RELA)
            continue;

        ueec_elf_relocation_table table;

        status = ueec_elf_get_relocation_table(
            data, size, index, &table
        );

        if (status != UEEC_ELF_OK)
            return status;

        ++table_count;

        printf("\nRelocation table [%" PRIu64 "]\n",
               index);

        printf("  Format: %s\n",
               table.has_addend ? "RELA" : "REL");

        printf("  Symbol table index: %" PRIu64 "\n",
               table.symbol_table_index);

        printf("  Target section index: %" PRIu64 "\n",
               table.target_section_index);

        printf("  Entry count: %" PRIu64 "\n",
               table.count);

        printf("  Entry size: %" PRIu64 "\n",
               table.entry_size);

        for (uint64_t n = 0; n < table.count; ++n) {
            ueec_elf_relocation relocation;
            ueec_elf_string_view name;

            status = ueec_elf_parse_relocation(
                data, size, index, n, &relocation
            );

            if (status != UEEC_ELF_OK)
                return status;

            status = ueec_elf_get_symbol_name(
                data,
                size,
                table.symbol_table_index,
                relocation.symbol_index,
                &name
            );

            if (status != UEEC_ELF_OK)
                return status;

            ++relocation_count;

            printf("\nRelocation [%" PRIu64 "]\n", n);

            printf("  Offset: 0x%" PRIx64 "\n",
                   relocation.offset);

            printf("  Info: 0x%" PRIx64 "\n",
                   relocation.info);

            printf("  Symbol index: %" PRIu32 "\n",
                   relocation.symbol_index);

            printf("  Type: %" PRIu32 "\n",
                   relocation.type);

            printf("  Symbol name: ");
            print_name(&name);
            putchar('\n');

            if (relocation.has_addend)
                printf("  Addend: %" PRId64 "\n",
                       relocation.addend);
            else
                printf("  Addend: IMPLICIT\n");
        }
    }

    printf("\nRelocation tables: %" PRIu64 "\n",
           table_count);

    printf("Total relocations: %" PRIu64 "\n",
           relocation_count);

    printf("Relocation table decoding: PASS\n");

    return UEEC_ELF_OK;
}

int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(
            stderr,
            "Usage: %s <elf-file>\n",
            argv[0]
        );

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

    printf("File: %s\n", argv[1]);

    ueec_elf_status status =
        inspect_relocations(data, size);

    free(data);

    if (status != UEEC_ELF_OK) {
        fprintf(
            stderr,
            "ELF error: %s\n",
            ueec_elf_status_string(status)
        );

        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

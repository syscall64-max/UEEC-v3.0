#include "elf_symbol.h"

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

static ueec_elf_status inspect_symbols(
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
    uint64_t total_symbols = 0;

    for (uint64_t index = 0;
         index < sections.count;
         ++index) {

        ueec_elf_section section;

        status = ueec_elf_parse_section(
            data, size, index, &section
        );

        if (status != UEEC_ELF_OK)
            return status;

        if (section.type != SHT_SYMTAB &&
            section.type != SHT_DYNSYM)
            continue;

        ueec_elf_symbol_table table;

        status = ueec_elf_get_symbol_table(
            data, size, index, &table
        );

        if (status != UEEC_ELF_OK)
            return status;

        ++table_count;

        printf("\nSymbol table [%" PRIu64 "]\n", index);

        printf("  String table index: %" PRIu64 "\n",
               table.string_table_index);

        printf("  Entry count: %" PRIu64 "\n",
               table.count);

        printf("  Entry size: %" PRIu64 "\n",
               table.entry_size);

        printf("  First nonlocal: %" PRIu64 "\n",
               table.first_nonlocal);

        for (uint64_t n = 0; n < table.count; ++n) {
            ueec_elf_symbol symbol;
            ueec_elf_string_view name;

            status = ueec_elf_parse_symbol(
                data, size, index, n, &symbol
            );

            if (status != UEEC_ELF_OK)
                return status;

            status = ueec_elf_get_symbol_name(
                data, size, index, n, &name
            );

            if (status != UEEC_ELF_OK)
                return status;

            ++total_symbols;

            printf("\nSymbol [%" PRIu64 "]\n", n);

            printf("  Name offset: %" PRIu32 "\n",
                   symbol.name);

            printf("  Name: ");
            print_name(&name);
            putchar('\n');

            printf("  Value: 0x%" PRIx64 "\n",
                   symbol.value);

            printf("  Size: %" PRIu64 "\n",
                   symbol.size);

            printf("  Info: %u\n",
                   (unsigned)symbol.info);

            printf("  Other: %u\n",
                   (unsigned)symbol.other);

            printf("  Bind: %u\n",
                   (unsigned)ELF64_ST_BIND(symbol.info));

            printf("  Type: %u\n",
                   (unsigned)ELF64_ST_TYPE(symbol.info));

            printf("  Visibility: %u\n",
                   (unsigned)ELF64_ST_VISIBILITY(symbol.other));

            printf("  Section index: %u\n",
                   (unsigned)symbol.section_index);
        }
    }

    printf("\nSymbol tables: %" PRIu64 "\n", table_count);

    printf("Total symbols: %" PRIu64 "\n", total_symbols);

    printf("Symbol table decoding: PASS\n");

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
        inspect_symbols(data, size);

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

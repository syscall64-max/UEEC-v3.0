#include "elf_header.h"
#include "elf_section.h"
#include "elf_string.h"
#include "elf_payload.h"
#include "elf_symbol.h"
#include "elf_relocation.h"

#include <elf.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#define MAX_FILE_SIZE (64L * 1024L * 1024L)

typedef struct {
    uint64_t section_names;
    uint64_t section_name_bytes;

    uint64_t inactive_sections;
    uint64_t file_sections;
    uint64_t zero_fill_sections;

    uint64_t file_bytes;
    uint64_t zero_fill_bytes;

    uint64_t symbol_tables;
    uint64_t symbols;
    uint64_t symbol_name_bytes;

    uint64_t rel_tables;
    uint64_t rela_tables;
    uint64_t rel_records;
    uint64_t rela_records;
} elf_statistics;

static bool accumulate(
    uint64_t *total,
    uint64_t value
)
{
    if (value > UINT64_MAX - *total) {
        fprintf(stderr, "Aggregate value overflow\n");
        return false;
    }

    *total += value;

    return true;
}

static bool check_status(
    ueec_elf_status status,
    const char *operation,
    uint64_t section_index
)
{
    if (status == UEEC_ELF_OK)
        return true;

    fprintf(
        stderr,
        "%s [section %" PRIu64 "]: %s\n",
        operation,
        section_index,
        ueec_elf_status_string(status)
    );

    return false;
}

static bool inspect(
    const uint8_t *data,
    size_t size
)
{
    ueec_elf_header header;
    ueec_elf_section_table sections;

    ueec_elf_status status =
        ueec_elf_parse_header(
            data, size, &header
        );

    if (!check_status(status, "ELF header", 0))
        return false;

    status = ueec_elf_get_section_table(
        data, size, &sections
    );

    if (!check_status(status, "Section table", 0))
        return false;

    elf_statistics stats = {0};

    for (uint64_t index = 0;
         index < sections.count;
         ++index) {

        ueec_elf_section section;

        status = ueec_elf_parse_section(
            data, size, index, &section
        );

        if (!check_status(
                status, "Section header", index))
            return false;

        /* Section name decoding. */

        if (sections.name_table_index != SHN_UNDEF) {
            ueec_elf_string_view name;

            status = ueec_elf_get_section_name(
                data, size, index, &name
            );

            if (!check_status(
                    status, "Section name", index))
                return false;

            ++stats.section_names;

            if (!accumulate(
                    &stats.section_name_bytes,
                    name.length))
                return false;
        }

        /* Section payload decoding. */

        ueec_elf_payload payload;

        status = ueec_elf_get_section_payload(
            data, size, index, &payload
        );

        if (!check_status(
                status, "Section payload", index))
            return false;

        switch (payload.kind) {
        case UEEC_ELF_PAYLOAD_NONE:
            ++stats.inactive_sections;
            break;

        case UEEC_ELF_PAYLOAD_FILE:
            ++stats.file_sections;

            if (!accumulate(
                    &stats.file_bytes,
                    payload.file_size))
                return false;

            break;

        case UEEC_ELF_PAYLOAD_ZERO_FILL:
            ++stats.zero_fill_sections;

            if (!accumulate(
                    &stats.zero_fill_bytes,
                    payload.logical_size))
                return false;

            break;

        default:
            fprintf(stderr, "Unknown payload kind\n");
            return false;
        }

        /* Symbol tables. */

        if (section.type == SHT_SYMTAB ||
            section.type == SHT_DYNSYM) {

            ueec_elf_symbol_table table;

            status = ueec_elf_get_symbol_table(
                data, size, index, &table
            );

            if (!check_status(
                    status, "Symbol table", index))
                return false;

            ++stats.symbol_tables;

            for (uint64_t n = 0;
                 n < table.count;
                 ++n) {

                ueec_elf_symbol symbol;
                ueec_elf_string_view name;

                status = ueec_elf_parse_symbol(
                    data, size, index, n, &symbol
                );

                if (!check_status(
                        status, "Symbol record", index))
                    return false;

                status = ueec_elf_get_symbol_name(
                    data, size, index, n, &name
                );

                if (!check_status(
                        status, "Symbol name", index))
                    return false;

                if (!accumulate(&stats.symbols, 1))
                    return false;

                if (!accumulate(
                        &stats.symbol_name_bytes,
                        name.length))
                    return false;
            }
        }

        /* Relocation tables. */

        if (section.type == SHT_REL ||
            section.type == SHT_RELA) {

            ueec_elf_relocation_table table;

            status = ueec_elf_get_relocation_table(
                data, size, index, &table
            );

            if (!check_status(
                    status, "Relocation table", index))
                return false;

            if (table.has_addend)
                ++stats.rela_tables;
            else
                ++stats.rel_tables;

            for (uint64_t n = 0;
                 n < table.count;
                 ++n) {

                ueec_elf_relocation relocation;

                status = ueec_elf_parse_relocation(
                    data, size, index, n, &relocation
                );

                if (!check_status(
                        status, "Relocation", index))
                    return false;

                ueec_elf_string_view name;

                status = ueec_elf_get_symbol_name(
                    data,
                    size,
                    table.symbol_table_index,
                    relocation.symbol_index,
                    &name
                );

                if (!check_status(
                        status, "Relocation symbol", index))
                    return false;

                uint64_t *counter =
                    relocation.has_addend
                        ? &stats.rela_records
                        : &stats.rel_records;

                if (!accumulate(counter, 1))
                    return false;
            }
        }
    }

    printf("Class: %u\n",
           (unsigned)header.ident.elf_class);

    printf("Encoding: %u\n",
           (unsigned)header.ident.encoding);

    printf("Machine: %u\n",
           (unsigned)header.machine);

    printf("ELF type: %u\n",
           (unsigned)header.type);

    printf("Flags: 0x%" PRIx32 "\n",
           header.flags);

    printf("Entry: 0x%" PRIx64 "\n",
           header.entry);

    printf("Section count: %" PRIu64 "\n",
           sections.count);

    printf("Section names: %" PRIu64 "\n",
           stats.section_names);

    printf("Section name bytes: %" PRIu64 "\n",
           stats.section_name_bytes);

    printf("Inactive sections: %" PRIu64 "\n",
           stats.inactive_sections);

    printf("File sections: %" PRIu64 "\n",
           stats.file_sections);

    printf("Zero-fill sections: %" PRIu64 "\n",
           stats.zero_fill_sections);

    printf("File bytes: %" PRIu64 "\n",
           stats.file_bytes);

    printf("Zero-fill bytes: %" PRIu64 "\n",
           stats.zero_fill_bytes);

    printf("Symbol tables: %" PRIu64 "\n",
           stats.symbol_tables);

    printf("Symbols: %" PRIu64 "\n",
           stats.symbols);

    printf("Symbol name bytes: %" PRIu64 "\n",
           stats.symbol_name_bytes);

    printf("REL tables: %" PRIu64 "\n",
           stats.rel_tables);

    printf("RELA tables: %" PRIu64 "\n",
           stats.rela_tables);

    printf("REL records: %" PRIu64 "\n",
           stats.rel_records);

    printf("RELA records: %" PRIu64 "\n",
           stats.rela_records);

    printf("Integrated ELF inspection: PASS\n");

    return true;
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

    ok = inspect(data, size);

    free(data);

    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}

#include "ir_elf_import.h"

#include "elf_header.h"
#include "elf_section.h"
#include "elf_payload.h"
#include "elf_string.h"
#include "elf_symbol.h"
#include "elf_relocation.h"

#include <elf.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-48s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static void require(bool condition)
{
    if (!condition) {
        fprintf(stderr, "Importer test setup failed\n");
        exit(EXIT_FAILURE);
    }
}

static uint8_t *read_file(
    const char *path,
    size_t *size
)
{
    FILE *file = fopen(path, "rb");

    require(file != NULL);
    require(fseek(file, 0, SEEK_END) == 0);

    long length = ftell(file);

    require(length >= 0);
    require(
        (unsigned long)length <=
        UEEC_IR_MAX_ELF_INPUT_SIZE
    );

    require(fseek(file, 0, SEEK_SET) == 0);

    *size = (size_t)length;

    uint8_t *data = malloc(*size ? *size : 1);

    require(data != NULL);
    require(fread(data, 1, *size, file) == *size);
    require(!ferror(file));
    require(fclose(file) == 0);

    return data;
}

static bool compare_sections(
    const uint8_t *data,
    size_t size,
    const ueec_ir_module *module
)
{
    ueec_elf_section_table table;

    if (ueec_elf_get_section_table(
            data, size, &table
        ) != UEEC_ELF_OK)
        return false;

    if (table.count !=
        ueec_ir_module_section_count(module))
        return false;

    for (uint64_t i = 0; i < table.count; ++i) {

        ueec_elf_section raw;

        ueec_elf_payload raw_payload;

        ueec_elf_string_view raw_name = {0};

        if (ueec_elf_parse_section(
                data, size, i, &raw
            ) != UEEC_ELF_OK ||
            ueec_elf_get_section_payload(
                data, size, i, &raw_payload
            ) != UEEC_ELF_OK)
            return false;

        if (table.name_table_index != SHN_UNDEF &&
            ueec_elf_get_section_name(
                data, size, i, &raw_name
            ) != UEEC_ELF_OK)
            return false;

        const ueec_ir_section *section =
            ueec_ir_module_find_source_section(
                module, i
            );

        const ueec_ir_section_desc *desc =
            ueec_ir_section_get_desc(section);

        if (!desc ||
            desc->id != i + 1 ||
            desc->source_index != i ||
            desc->source_name_offset != raw.name ||
            desc->source_type != raw.type ||
            desc->source_flags != raw.flags ||
            desc->source_address != raw.address ||
            desc->source_file_offset != raw.offset ||
            desc->source_size != raw.size ||
            desc->source_link != raw.link ||
            desc->source_info != raw.info ||
            desc->alignment != raw.alignment ||
            desc->source_entry_size != raw.entry_size)
            return false;

        ueec_ir_name_view name =
            ueec_ir_section_get_name(section);

        if (name.length != raw_name.length)
            return false;

        if (raw_name.data) {

            if (!name.data ||
                name.data == raw_name.data ||
                memcmp(
                    name.data,
                    raw_name.data,
                    name.length
                ) != 0)
                return false;

        } else if (name.data) {

            return false;
        }

        ueec_ir_payload_view payload;

        if (ueec_ir_payload_get(
                ueec_ir_section_get_payload(section),
                &payload
            ) != UEEC_IR_OK)
            return false;

        if (payload.file_size != raw_payload.file_size ||
            payload.logical_size !=
                raw_payload.logical_size)
            return false;

        if (raw_payload.kind == UEEC_ELF_PAYLOAD_NONE &&
            payload.kind != UEEC_IR_PAYLOAD_NONE)
            return false;

        if (raw_payload.kind == UEEC_ELF_PAYLOAD_FILE &&
            payload.kind != UEEC_IR_PAYLOAD_FILE)
            return false;

        if (raw_payload.kind == UEEC_ELF_PAYLOAD_ZERO_FILL &&
            payload.kind != UEEC_IR_PAYLOAD_ZERO_FILL)
            return false;

        if (payload.file_size != 0 &&
            (!payload.data ||
             payload.data == raw_payload.data ||
             memcmp(
                 payload.data,
                 raw_payload.data,
                 payload.file_size
             ) != 0))
            return false;
    }

    return true;
}

static bool compare_symbols(
    const uint8_t *data,
    size_t size,
    const ueec_ir_module *module
)
{
    ueec_elf_section_table sections;

    if (ueec_elf_get_section_table(
            data, size, &sections
        ) != UEEC_ELF_OK)
        return false;

    size_t total = 0;

    for (uint64_t i = 0;
         i < sections.count;
         ++i) {

        ueec_elf_section section;

        if (ueec_elf_parse_section(
                data, size, i, &section
            ) != UEEC_ELF_OK)
            return false;

        if (section.type != SHT_SYMTAB &&
            section.type != SHT_DYNSYM)
            continue;

        ueec_elf_symbol_table table;

        if (ueec_elf_get_symbol_table(
                data, size, i, &table
            ) != UEEC_ELF_OK)
            return false;

        for (uint64_t j = 0;
             j < table.count;
             ++j) {

            ueec_elf_symbol raw;

            ueec_elf_string_view raw_name;

            if (ueec_elf_parse_symbol(
                    data, size, i, j, &raw
                ) != UEEC_ELF_OK ||
                ueec_elf_get_symbol_name(
                    data, size, i, j, &raw_name
                ) != UEEC_ELF_OK)
                return false;

            const ueec_ir_symbol *symbol =
                ueec_ir_module_find_source_symbol(
                    module, i, j
                );

            const ueec_ir_symbol_desc *desc =
                ueec_ir_symbol_get_desc(symbol);

            if (!desc ||
                desc->id != (uint64_t)total + 1 ||
                desc->table_section_id != i + 1 ||
                desc->source_table_index != i ||
                desc->source_index != j ||
                desc->source_name_offset != raw.name ||
                desc->source_info != raw.info ||
                desc->source_other != raw.other ||
                desc->source_section_index !=
                    raw.section_index ||
                desc->value != raw.value ||
                desc->size != raw.size)
                return false;

            if (desc->state !=
                    ueec_ir_elf_symbol_state(
                        raw.section_index
                    ) ||
                desc->binding !=
                    ueec_ir_elf_symbol_binding(raw.info) ||
                desc->type !=
                    ueec_ir_elf_symbol_type(raw.info) ||
                desc->visibility !=
                    ueec_ir_elf_symbol_visibility(raw.other))
                return false;

            uint64_t expected_section =
                desc->state ==
                    UEEC_IR_SYMBOL_SECTION_RELATIVE
                ? (uint64_t)raw.section_index + 1
                : 0;

            if (desc->section_id != expected_section ||
                ueec_ir_module_symbol_at(
                    module, total
                ) != symbol)
                return false;

            ueec_ir_name_view name =
                ueec_ir_symbol_get_name(symbol);

            if (!name.data ||
                name.data == raw_name.data ||
                name.length != raw_name.length ||
                memcmp(
                    name.data,
                    raw_name.data,
                    name.length
                ) != 0)
                return false;

            ++total;
        }
    }

    return total ==
           ueec_ir_module_symbol_count(module);
}


static bool compare_relocations(
    const uint8_t *data,
    size_t size,
    const ueec_ir_module *module
)
{
    ueec_elf_section_table sections;

    if (ueec_elf_get_section_table(
            data, size, &sections
        ) != UEEC_ELF_OK)
        return false;

    const ueec_ir_source *source =
        ueec_ir_module_source(module);

    size_t total = 0;

    for (uint64_t i = 0; i < sections.count; ++i) {

        ueec_elf_section section;

        if (ueec_elf_parse_section(
                data, size, i, &section
            ) != UEEC_ELF_OK)
            return false;

        if (section.type != SHT_REL &&
            section.type != SHT_RELA)
            continue;

        ueec_elf_relocation_table table;

        if (ueec_elf_get_relocation_table(
                data, size, i, &table
            ) != UEEC_ELF_OK)
            return false;

        for (uint64_t j = 0; j < table.count; ++j) {

            ueec_elf_relocation raw;

            if (ueec_elf_parse_relocation(
                    data, size, i, j, &raw
                ) != UEEC_ELF_OK)
                return false;

            const ueec_ir_relocation *relocation =
                ueec_ir_module_find_source_relocation(
                    module, i, j
                );

            const ueec_ir_relocation_desc *desc =
                ueec_ir_relocation_get_desc(relocation);

            const ueec_ir_symbol_desc *symbol =
                ueec_ir_symbol_get_desc(
                    ueec_ir_module_find_source_symbol(
                        module,
                        table.symbol_table_index,
                        raw.symbol_index
                    )
                );

            if (!desc || !symbol)
                return false;

            if (desc->id != (uint64_t)total + 1 ||
                desc->table_section_id != i + 1 ||
                desc->source_table_index != i ||
                desc->source_index != j)
                return false;

            if (desc->target_section_id !=
                    table.target_section_index + 1 ||
                desc->source_target_section_index !=
                    table.target_section_index ||
                desc->symbol_table_section_id !=
                    table.symbol_table_index + 1 ||
                desc->source_symbol_table_index !=
                    table.symbol_table_index ||
                desc->symbol_id != symbol->id ||
                desc->source_symbol_index !=
                    raw.symbol_index)
                return false;

            if (desc->offset != raw.offset ||
                desc->type != raw.type ||
                desc->source_info != raw.info ||
                desc->field_size != 0)
                return false;

            ueec_ir_relocation_addend_kind kind =
                raw.has_addend
                ? UEEC_IR_RELOC_ADDEND_EXPLICIT
                : UEEC_IR_RELOC_ADDEND_IMPLICIT;

            if (desc->addend_kind != kind ||
                desc->addend !=
                    (raw.has_addend ? raw.addend : 0))
                return false;

            if (desc->source_namespace.format !=
                    source->format ||
                desc->source_namespace.machine !=
                    source->elf.machine ||
                desc->source_namespace.object_class !=
                    source->elf.elf_class ||
                desc->source_namespace.encoding !=
                    source->elf.encoding)
                return false;

            if (ueec_ir_module_relocation_at(
                    module, total
                ) != relocation)
                return false;

            ++total;
        }
    }

    return total ==
           ueec_ir_module_relocation_count(module);
}

static bool test_object(const char *path)
{
    size_t size;

    uint8_t *data = read_file(path, &size);

    ueec_ir_module *module = NULL;
    ueec_ir_import_result diagnostic;

    ueec_ir_status status =
        ueec_ir_import_elf_module(
            data, size,
            path, strlen(path),
            &module, &diagnostic
        );

    if (status != UEEC_IR_OK || !module) {

        fprintf(stderr,
                "Import error: status=%u ELF=%u "
                "phase=%u validation=%u\n",
                (unsigned)status,
                (unsigned)diagnostic.elf_status,
                (unsigned)diagnostic.phase,
                (unsigned)diagnostic.validation.status);

        free(data);
        ueec_ir_module_destroy(&module);

        return false;
    }

    bool ok =
        diagnostic.phase == UEEC_IR_IMPORT_NONE &&
        compare_sections(data, size, module) &&
        compare_symbols(data, size, module) &&
        compare_relocations(data, size, module);

    free(data);

    /* The imported module must own its data. */

    ok = ok &&
        ueec_ir_validate_elf_module(
            module, NULL
        ) == UEEC_IR_OK;

    ueec_ir_module_destroy(&module);

    return ok && module == NULL;
}

static void check_patch(
    const char *name,
    const uint8_t *data,
    size_t size,
    size_t offset,
    size_t width,
    uint64_t value,
    ueec_ir_status expected,
    ueec_elf_status expected_elf
)
{
    require(offset <= size);
    require(width <= size - offset);
    require(width <= 8);

    uint8_t *copy = malloc(size);

    require(copy != NULL);

    memcpy(copy, data, size);

    for (size_t i = 0; i < width; ++i)
        copy[offset + i] =
            (uint8_t)(value >> (8 * i));

    ueec_ir_module *module = NULL;
    ueec_ir_import_result diagnostic;

    ueec_ir_status status =
        ueec_ir_import_elf_module(
            copy, size,
            NULL, 0,
            &module, &diagnostic
        );

    bool ok =
        status == expected &&
        module == NULL &&
        diagnostic.status == expected &&
        diagnostic.elf_status == expected_elf;

    if (!ok)
        fprintf(stderr,
                "%s: status=%u ELF=%u phase=%u\n",
                name,
                (unsigned)status,
                (unsigned)diagnostic.elf_status,
                (unsigned)diagnostic.phase);

    report(name, ok);

    ueec_ir_module_destroy(&module);
    free(copy);
}

static bool test_rejected_executable(
    const char *path
)
{
    size_t size;

    uint8_t *data = read_file(path, &size);

    ueec_elf_header header;

    require(
        ueec_elf_parse_header(
            data, size, &header
        ) == UEEC_ELF_OK
    );

    require(header.type == ET_EXEC);

    ueec_ir_module *module = NULL;

    ueec_ir_import_result diagnostic;

    ueec_ir_status status =
        ueec_ir_import_elf_module(
            data, size,
            path, strlen(path),
            &module, &diagnostic
        );

    bool ok =
        status == UEEC_IR_UNSUPPORTED_SOURCE &&
        module == NULL &&
        diagnostic.status == status &&
        diagnostic.elf_status == UEEC_ELF_OK &&
        diagnostic.phase == UEEC_IR_IMPORT_HEADER;

    ueec_ir_module_destroy(&module);
    free(data);

    return ok;
}

int main(int argc, char *argv[])
{
    if (argc > 1) {

        bool corpus =
            strcmp(argv[1], "--corpus") == 0;

        bool reject =
            strcmp(argv[1], "--reject-exec") == 0;

        if ((!corpus && !reject) || argc < 3) {

            fprintf(stderr,
                    "Usage: %s "
                    "[--corpus|--reject-exec files...]\n",
                    argv[0]);

            return EXIT_FAILURE;
        }

        for (int i = 2; i < argc; ++i)

            report(
                argv[i],
                corpus
                ? test_object(argv[i])
                : test_rejected_executable(argv[i])
            );

        printf("\nPassed: %u\n", passed);
        printf("Failed: %u\n", failed);
        printf("Total:  %u\n", passed + failed);

        return failed ? EXIT_FAILURE : EXIT_SUCCESS;
    }

    const char *profiles[] = {
        "x86_64", "i386", "x32",
        "aarch64", "aarch64_be", "armv7",
        "rv64", "rv32"
    };

    for (size_t i = 0;
         i < sizeof(profiles) / sizeof(profiles[0]);
         ++i) {

        char path[256];
        char label[80];

        snprintf(
            path, sizeof(path),
            "../07_multi_architecture/reloc.%s.o",
            profiles[i]
        );

        snprintf(
            label, sizeof(label),
            "Relocation import: %s",
            profiles[i]
        );

        report(label, test_object(path));
    }

    const char *objects[] = {
        "../01_write/write.o",
        "../01_write/write.pie.o",
        "../02_data/data.o",
        "../02_data/data.pie.o",
        "../03_bss/bss.o",
        "../03_bss/bss.pie.o",
        "../04_functions/functions.o",
        "../04_functions/functions.sections.o",
        "../06_multiple_objects/main.o",
        "../06_multiple_objects/add.o",
        "../06_multiple_objects/multiply.o"
    };

    for (size_t i = 0;
         i < sizeof(objects) / sizeof(objects[0]);
         ++i)
        report(objects[i], test_object(objects[i]));

    /* Negative tests use only modified memory copies. */

    size_t size;

    uint8_t *data = read_file(
        "../06_multiple_objects/main.o", &size
    );

    ueec_elf_header header;
    ueec_elf_section_table sections;

    require(
        ueec_elf_parse_header(
            data, size, &header
        ) == UEEC_ELF_OK
    );

    require(header.ident.elf_class == ELFCLASS64);
    require(header.ident.encoding == ELFDATA2LSB);

    require(
        ueec_elf_get_section_table(
            data, size, &sections
        ) == UEEC_ELF_OK
    );

    uint64_t table_index = UINT64_MAX;
    ueec_elf_section raw_table = {0};

    for (uint64_t i = 0; i < sections.count; ++i) {

        ueec_elf_section section;

        require(
            ueec_elf_parse_section(
                data, size, i, &section
            ) == UEEC_ELF_OK
        );

        if (section.type == SHT_RELA &&
            section.size != 0) {

            table_index = i;
            raw_table = section;
            break;
        }
    }

    require(table_index != UINT64_MAX);
    require(sections.entry_size == 64);
    require(raw_table.entry_size == 24);

    size_t header_offset =
        (size_t)sections.offset +
        (size_t)table_index * sections.entry_size;

    size_t record_offset =
        (size_t)raw_table.offset;

    check_patch(
        "Invalid relocation entry size",
        data, size,
        header_offset + 56, 8, 0,
        UEEC_IR_INVALID_SOURCE,
        UEEC_ELF_INVALID_RELOCATION_TABLE
    );

    check_patch(
        "Invalid relocation table link",
        data, size,
        header_offset + 40, 4, 0,
        UEEC_IR_INVALID_SOURCE,
        UEEC_ELF_INVALID_RELOCATION_TABLE
    );

    check_patch(
        "Invalid relocation target",
        data, size,
        header_offset + 44, 4, 0,
        UEEC_IR_INVALID_SOURCE,
        UEEC_ELF_INVALID_RELOCATION_TARGET
    );

    check_patch(
        "Invalid relocation symbol index",
        data, size,
        record_offset + 12, 4, UINT32_MAX,
        UEEC_IR_INVALID_SOURCE,
        UEEC_ELF_INVALID_RELOCATION_SYMBOL
    );

    check_patch(
        "Relocation offset outside target",
        data, size,
        record_offset, 8, UINT64_MAX,
        UEEC_IR_INVALID_RELOCATION_RANGE,
        UEEC_ELF_OK
    );

#ifdef SHT_RELR
    check_patch(
        "Unsupported RELR table",
        data, size,
        header_offset + 4, 4, SHT_RELR,
        UEEC_IR_UNSUPPORTED_SOURCE,
        UEEC_ELF_OK
    );
#endif

    ueec_ir_module *module = NULL;

    require(
        ueec_ir_import_elf_module(
            data, size,
            NULL, 0,
            &module, NULL
        ) == UEEC_IR_OK
    );

    ueec_ir_module *original = module;

    report(
        "Occupied importer output preserved",
        ueec_ir_import_elf_module(
            data, size,
            NULL, 0,
            &module, NULL
        ) == UEEC_IR_INVALID_ARGUMENT &&
        module == original
    );

    report(
        "NULL importer output rejected",
        ueec_ir_import_elf_module(
            data, size,
            NULL, 0,
            NULL, NULL
        ) == UEEC_IR_INVALID_ARGUMENT
    );

    ueec_ir_module_destroy(&module);
    free(data);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}

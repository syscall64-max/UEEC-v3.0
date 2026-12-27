#include "ir_elf_import.h"

#include "elf_header.h"
#include "elf_section.h"
#include "elf_payload.h"
#include "elf_string.h"
#include "elf_symbol.h"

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

static bool test_object(const char *path)
{
    size_t size;

    uint8_t *data = read_file(path, &size);

    ueec_ir_module *module = NULL;

    ueec_ir_import_result diagnostic;

    ueec_ir_status status =
        ueec_ir_import_elf_symbols(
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
        ueec_ir_module_relocation_count(module) == 0;

    free(data);

    ok = ok &&
        ueec_ir_validate_elf_symbols(
            module, NULL
        ) == UEEC_IR_OK;

    ueec_ir_module_destroy(&module);

    return ok;
}

static void check_failure(
    const char *name,
    const uint8_t *data,
    size_t size,
    ueec_ir_status expected,
    ueec_elf_status expected_elf,
    ueec_ir_import_phase phase,
    uint64_t section_index,
    uint64_t record_index
)
{
    ueec_ir_module *module = NULL;

    ueec_ir_import_result diagnostic;

    ueec_ir_status status =
        ueec_ir_import_elf_symbols(
            data, size,
            NULL, 0,
            &module, &diagnostic
        );

    bool ok =
        status == expected &&
        module == NULL &&
        diagnostic.status == expected &&
        diagnostic.elf_status == expected_elf &&
        diagnostic.phase == phase &&
        diagnostic.source_section_index ==
            section_index &&
        diagnostic.source_record_index ==
            record_index;

    if (phase == UEEC_IR_IMPORT_VALIDATION)

        ok = ok &&
            diagnostic.validation.status == expected &&
            diagnostic.validation.entity ==
                UEEC_IR_VALIDATION_SYMBOL;

    report(name, ok);

    ueec_ir_module_destroy(&module);
}

int main(void)
{
    const char *profiles[] = {
        "x86_64",
        "i386",
        "x32",
        "aarch64",
        "aarch64_be",
        "armv7",
        "rv64",
        "rv32"
    };

    for (size_t i = 0; i < 8; ++i) {

        char path[256];
        char label[80];

        snprintf(
            path, sizeof(path),
            "../07_multi_architecture/storage.%s.o",
            profiles[i]
        );

        snprintf(
            label, sizeof(label),
            "Symbol import: %s",
            profiles[i]
        );

        report(label, test_object(path));
    }

    report("Symbol import: Stage 06 main.o",
           test_object(
               "../06_multiple_objects/main.o"
           ));

    report("Symbol import: Stage 06 add.o",
           test_object(
               "../06_multiple_objects/add.o"
           ));

    report("Symbol import: Stage 06 multiply.o",
           test_object(
               "../06_multiple_objects/multiply.o"
           ));

    report("Symbol import: Stage 04 functions",
           test_object(
               "../04_functions/functions.sections.o"
           ));

    report("Symbol import: RV64 relocation probe",
           test_object(
               "../07_multi_architecture/reloc.rv64.o"
           ));

    report("Symbol import: RV32 relocation probe",
           test_object(
               "../07_multi_architecture/reloc.rv32.o"
           ));

    size_t size;

    uint8_t *data = read_file(
        "../06_multiple_objects/main.o",
        &size
    );

    ueec_elf_section_table sections;

    require(
        ueec_elf_get_section_table(
            data, size, &sections
        ) == UEEC_ELF_OK
    );

    uint64_t table_index = UINT64_MAX;

    ueec_elf_section raw_table = {0};

    for (uint64_t i = 0;
         i < sections.count;
         ++i) {

        ueec_elf_section section;

        require(
            ueec_elf_parse_section(
                data, size, i, &section
            ) == UEEC_ELF_OK
        );

        if (section.type == SHT_SYMTAB) {

            table_index = i;
            raw_table = section;

            break;
        }
    }

    require(table_index != UINT64_MAX);

    ueec_elf_symbol_table table;

    require(
        ueec_elf_get_symbol_table(
            data, size,
            table_index, &table
        ) == UEEC_ELF_OK
    );

    require(table.count > 1);
    require(table.entry_size == 24);
    require(table.first_nonlocal > 1);
    require(sections.count + 1 < SHN_LORESERVE);

    size_t header_offset =
        (size_t)sections.offset +
        (size_t)table_index * sections.entry_size;

    size_t first_record =
        (size_t)raw_table.offset;

    size_t second_record =
        first_record + (size_t)table.entry_size;

    /* All changes below affect only the memory copy. */

    uint8_t saved_entry_size[8];

    memcpy(
        saved_entry_size,
        data + header_offset + 56,
        sizeof(saved_entry_size)
    );

    memset(data + header_offset + 56, 0, 8);

    check_failure(
        "Invalid source symbol table entry size",
        data, size,
        UEEC_IR_INVALID_SOURCE,
        UEEC_ELF_INVALID_SYMBOL_TABLE,
        UEEC_IR_IMPORT_SYMBOL,
        table_index, UINT64_MAX
    );

    memcpy(
        data + header_offset + 56,
        saved_entry_size,
        sizeof(saved_entry_size)
    );

    uint8_t saved_link[4];

    memcpy(
        saved_link,
        data + header_offset + 40,
        sizeof(saved_link)
    );

    memset(data + header_offset + 40, 0, 4);

    check_failure(
        "Invalid source symbol table link",
        data, size,
        UEEC_IR_INVALID_SOURCE,
        UEEC_ELF_INVALID_SYMBOL_TABLE,
        UEEC_IR_IMPORT_SYMBOL,
        table_index, UINT64_MAX
    );

    memcpy(
        data + header_offset + 40,
        saved_link,
        sizeof(saved_link)
    );

    uint8_t saved_name[4];

    memcpy(
        saved_name,
        data + second_record,
        sizeof(saved_name)
    );

    memset(data + second_record, 0xFF, 4);

    check_failure(
        "Invalid source symbol name offset",
        data, size,
        UEEC_IR_INVALID_SOURCE,
        UEEC_ELF_INVALID_STRING_OFFSET,
        UEEC_IR_IMPORT_SYMBOL,
        table_index, 1
    );

    memcpy(
        data + second_record,
        saved_name,
        sizeof(saved_name)
    );

    uint8_t saved_section[2];

    memcpy(
        saved_section,
        data + second_record + 6,
        sizeof(saved_section)
    );

    uint16_t invalid_index =
        (uint16_t)(sections.count + 1);

    data[second_record + 6] =
        (uint8_t)invalid_index;

    data[second_record + 7] =
        (uint8_t)(invalid_index >> 8);

    check_failure(
        "Invalid source symbol section index",
        data, size,
        UEEC_IR_INVALID_SOURCE,
        UEEC_ELF_INVALID_SYMBOL_SECTION,
        UEEC_IR_IMPORT_SYMBOL,
        table_index, 1
    );

    data[second_record + 6] = 0xFF;
    data[second_record + 7] = 0xFF;

    check_failure(
        "Extended symbol section index unsupported",
        data, size,
        UEEC_IR_UNSUPPORTED_SOURCE,
        UEEC_ELF_UNSUPPORTED_EXTENDED_INDEX,
        UEEC_IR_IMPORT_SYMBOL,
        table_index, 1
    );

    memcpy(
        data + second_record + 6,
        saved_section,
        sizeof(saved_section)
    );

    uint8_t saved_info =
        data[second_record + 4];

    require((saved_info >> 4) == STB_LOCAL);

    data[second_record + 4] =
        (uint8_t)((saved_info & 0x0F) | 0x10);

    check_failure(
        "Invalid local symbol partition",
        data, size,
        UEEC_IR_INVALID_ELF_METADATA,
        UEEC_ELF_OK,
        UEEC_IR_IMPORT_VALIDATION,
        UINT64_MAX, UINT64_MAX
    );

    data[second_record + 4] = saved_info;

    uint8_t saved_value =
        data[first_record + 8];

    data[first_record + 8] = 1;

    check_failure(
        "Nonzero source null symbol",
        data, size,
        UEEC_IR_INVALID_ELF_METADATA,
        UEEC_ELF_OK,
        UEEC_IR_IMPORT_VALIDATION,
        UINT64_MAX, UINT64_MAX
    );

    data[first_record + 8] = saved_value;

    ueec_ir_module *module = NULL;

    require(
        ueec_ir_import_elf_symbols(
            data, size,
            NULL, 0,
            &module, NULL
        ) == UEEC_IR_OK
    );

    ueec_ir_module *original = module;

    report("Occupied symbol importer output preserved",
           ueec_ir_import_elf_symbols(
               data, size,
               NULL, 0,
               &module, NULL
           ) == UEEC_IR_INVALID_ARGUMENT &&
           module == original);

    report("NULL symbol importer output rejected",
           ueec_ir_import_elf_symbols(
               data, size,
               NULL, 0,
               NULL, NULL
           ) == UEEC_IR_INVALID_ARGUMENT);

    ueec_ir_module_destroy(&module);
    free(data);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}

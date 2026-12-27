#include "ir_elf_validate.h"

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
        fprintf(stderr, "ELF symbol test setup failed\n");
        exit(EXIT_FAILURE);
    }
}

static void check(
    const char *name,
    const ueec_ir_module *module,
    ueec_ir_status expected,
    ueec_ir_validation_entity entity,
    size_t index,
    uint64_t id
)
{
    ueec_ir_validation_result result = {0};

    ueec_ir_status status =
        ueec_ir_validate_elf_symbols(
            module, &result
        );

    report(name,
           status == expected &&
           result.status == expected &&
           result.entity == entity &&
           result.index == index &&
           result.id == id);
}

static void valid(
    const char *name,
    const ueec_ir_module *module
)
{
    check(name, module,
          UEEC_IR_OK,
          UEEC_IR_VALIDATION_NONE,
          SIZE_MAX, 0);
}

static void bad_table(
    const char *name,
    const ueec_ir_module *module
)
{
    check(name, module,
          UEEC_IR_INVALID_ELF_METADATA,
          UEEC_IR_VALIDATION_SECTION,
          3, 4);
}

static void bad_symbol(
    const char *name,
    const ueec_ir_module *module
)
{
    check(name, module,
          UEEC_IR_INVALID_ELF_METADATA,
          UEEC_IR_VALIDATION_SYMBOL,
          1, 2);
}

static void write_uint(
    uint8_t *data,
    size_t width,
    uint64_t value,
    bool little
)
{
    for (size_t i = 0; i < width; ++i) {

        size_t offset =
            little ? i : width - 1 - i;

        data[offset] =
            (uint8_t)(value >> (8 * i));
    }
}

static void add_section(
    ueec_ir_module *module,
    uint64_t id,
    uint32_t type,
    uint64_t flags,
    uint64_t offset,
    uint64_t entry_size,
    uint32_t link,
    uint32_t info,
    const uint8_t *data,
    size_t size
)
{
    const ueec_ir_section_desc desc = {
        .id = id,
        .source_index = id - 1,

        .kind =
            ueec_ir_elf_section_kind(type, flags),

        .attributes =
            ueec_ir_elf_section_attributes(type, flags),

        .alignment = 1,

        .source_type = type,
        .source_flags = flags,
        .source_file_offset = offset,
        .source_size = size,
        .source_entry_size = entry_size,
        .source_link = link,
        .source_info = info
    };

    ueec_ir_payload *payload = NULL;
    ueec_ir_section *section = NULL;

    require(
        ueec_ir_payload_create(
            type == SHT_NULL
                ? UEEC_IR_PAYLOAD_NONE
                : UEEC_IR_PAYLOAD_FILE,
            data, size, size, &payload
        ) == UEEC_IR_OK
    );

    require(
        ueec_ir_section_create(
            &desc, NULL, 0,
            &payload, &section
        ) == UEEC_IR_OK
    );

    require(
        ueec_ir_module_add_section(
            module, &section
        ) == UEEC_IR_OK
    );
}

static void add_symbol(
    ueec_ir_module *module,
    uint64_t index
)
{
    const ueec_ir_symbol_desc desc = {
        .id = index + 1,
        .table_section_id = 4,
        .source_table_index = 3,
        .source_index = index,

        .state = index
            ? UEEC_IR_SYMBOL_SECTION_RELATIVE
            : UEEC_IR_SYMBOL_UNDEFINED,

        .binding = index
            ? UEEC_IR_SYMBOL_BIND_GLOBAL
            : UEEC_IR_SYMBOL_BIND_LOCAL,

        .type = index
            ? UEEC_IR_SYMBOL_TYPE_FUNC
            : UEEC_IR_SYMBOL_TYPE_NOTYPE,

        .visibility = UEEC_IR_SYMBOL_VIS_DEFAULT,

        .section_id = index ? 2 : 0,
        .source_section_index = index ? 1 : 0,

        .value = index ? 4 : 0,
        .size = index ? 4 : 0,

        .source_name_offset = index ? 1 : 0,
        .source_info = index ? 0x12 : 0
    };

    ueec_ir_symbol *symbol = NULL;

    require(
        ueec_ir_symbol_create(
            &desc,
            index ? "function" : "",
            index ? 8 : 0,
            &symbol
        ) == UEEC_IR_OK
    );

    require(
        ueec_ir_module_add_symbol(
            module, &symbol
        ) == UEEC_IR_OK
    );
}

static ueec_ir_module *make_module(
    uint8_t elf_class,
    uint8_t encoding,
    bool complete
)
{
    bool elf64 = elf_class == ELFCLASS64;
    bool little = encoding == ELFDATA2LSB;

    size_t entry_size = elf64 ? 24 : 16;

    const ueec_ir_target target = {
        .data_endian = little
            ? UEEC_IR_ENDIAN_LITTLE
            : UEEC_IR_ENDIAN_BIG
    };

    const ueec_ir_source source = {
        .format = UEEC_IR_SOURCE_ELF,
        .file_size = 512,

        .elf = {
            .elf_class = elf_class,
            .encoding = encoding,
            .ident_version = EV_CURRENT,
            .object_type = ET_REL,

            .machine = elf64
                ? (little ? EM_X86_64 : EM_AARCH64)
                : (little ? EM_386 : EM_ARM),

            .header_version = EV_CURRENT,

            .section_table_offset = 256,
            .section_count = 4,
            .section_name_table_index = 0,
            .section_entry_size = elf64 ? 64 : 40
        }
    };

    ueec_ir_module *module = NULL;

    require(
        ueec_ir_module_create(
            &target, &source,
            NULL, 0, &module
        ) == UEEC_IR_OK
    );

    const uint8_t text[32] = {0};

    const uint8_t strings[] = "\0function";

    uint8_t raw_symbols[48] = {0};

    uint8_t *entry =
        raw_symbols + entry_size;

    write_uint(entry, 4, 1, little);

    if (elf64) {

        entry[4] = 0x12;

        write_uint(entry + 6, 2, 1, little);
        write_uint(entry + 8, 8, 4, little);
        write_uint(entry + 16, 8, 4, little);

    } else {

        write_uint(entry + 4, 4, 4, little);
        write_uint(entry + 8, 4, 4, little);

        entry[12] = 0x12;

        write_uint(entry + 14, 2, 1, little);
    }

    add_section(
        module, 1, SHT_NULL, 0,
        0, 0, 0, 0, NULL, 0
    );

    add_section(
        module, 2, SHT_PROGBITS,
        SHF_ALLOC | SHF_EXECINSTR,
        64, 0, 0, 0,
        text, sizeof(text)
    );

    add_section(
        module, 3, SHT_STRTAB, 0,
        96, 0, 0, 0,
        strings, sizeof(strings)
    );

    add_section(
        module, 4, SHT_SYMTAB, 0,
        128, entry_size, 2, 1,
        raw_symbols, entry_size * 2
    );

    add_symbol(module, 0);

    if (complete)
        add_symbol(module, 1);

    return module;
}

int main(void)
{
    ueec_ir_module *module = make_module(
        ELFCLASS64, ELFDATA2LSB, true
    );

    valid("ELF64 LE symbol table", module);

    ueec_ir_module *elf32 = make_module(
        ELFCLASS32, ELFDATA2LSB, true
    );

    valid("ELF32 LE symbol table", elf32);

    ueec_ir_module *big64 = make_module(
        ELFCLASS64, ELFDATA2MSB, true
    );

    valid("ELF64 BE symbol table", big64);

    ueec_ir_module *big32 = make_module(
        ELFCLASS32, ELFDATA2MSB, true
    );

    valid("ELF32 BE symbol table", big32);

    check("NULL module rejected",
          NULL,
          UEEC_IR_INVALID_ARGUMENT,
          UEEC_IR_VALIDATION_MODULE,
          SIZE_MAX, 0);

    report("Optional validation diagnostic",
           ueec_ir_validate_elf_symbols(module, NULL)
               == UEEC_IR_OK);

    report("ELF symbol state mapping",
           ueec_ir_elf_symbol_state(SHN_UNDEF)
               == UEEC_IR_SYMBOL_UNDEFINED &&
           ueec_ir_elf_symbol_state(SHN_ABS)
               == UEEC_IR_SYMBOL_ABSOLUTE &&
           ueec_ir_elf_symbol_state(SHN_COMMON)
               == UEEC_IR_SYMBOL_COMMON &&
           ueec_ir_elf_symbol_state(1)
               == UEEC_IR_SYMBOL_SECTION_RELATIVE &&
           ueec_ir_elf_symbol_state(SHN_LORESERVE)
               == UEEC_IR_SYMBOL_RESERVED);

    report("ELF symbol binding mapping",
           ueec_ir_elf_symbol_binding(0x00)
               == UEEC_IR_SYMBOL_BIND_LOCAL &&
           ueec_ir_elf_symbol_binding(0x10)
               == UEEC_IR_SYMBOL_BIND_GLOBAL &&
           ueec_ir_elf_symbol_binding(0x20)
               == UEEC_IR_SYMBOL_BIND_WEAK &&
           ueec_ir_elf_symbol_binding(0xA0)
               == UEEC_IR_SYMBOL_BIND_UNIQUE &&
           ueec_ir_elf_symbol_binding(0xF0)
               == UEEC_IR_SYMBOL_BIND_UNKNOWN);

    report("ELF symbol type mapping",
           ueec_ir_elf_symbol_type(0x10)
               == UEEC_IR_SYMBOL_TYPE_NOTYPE &&
           ueec_ir_elf_symbol_type(0x11)
               == UEEC_IR_SYMBOL_TYPE_OBJECT &&
           ueec_ir_elf_symbol_type(0x12)
               == UEEC_IR_SYMBOL_TYPE_FUNC &&
           ueec_ir_elf_symbol_type(0x13)
               == UEEC_IR_SYMBOL_TYPE_SECTION &&
           ueec_ir_elf_symbol_type(0x14)
               == UEEC_IR_SYMBOL_TYPE_FILE &&
           ueec_ir_elf_symbol_type(0x15)
               == UEEC_IR_SYMBOL_TYPE_COMMON &&
           ueec_ir_elf_symbol_type(0x16)
               == UEEC_IR_SYMBOL_TYPE_TLS &&
           ueec_ir_elf_symbol_type(0x1A)
               == UEEC_IR_SYMBOL_TYPE_IFUNC &&
           ueec_ir_elf_symbol_type(0x1F)
               == UEEC_IR_SYMBOL_TYPE_UNKNOWN);

    report("ELF visibility mapping preserves low bits",
           ueec_ir_elf_symbol_visibility(0x80)
               == UEEC_IR_SYMBOL_VIS_DEFAULT &&
           ueec_ir_elf_symbol_visibility(0x81)
               == UEEC_IR_SYMBOL_VIS_INTERNAL &&
           ueec_ir_elf_symbol_visibility(0x82)
               == UEEC_IR_SYMBOL_VIS_HIDDEN &&
           ueec_ir_elf_symbol_visibility(0x83)
               == UEEC_IR_SYMBOL_VIS_PROTECTED);

    ueec_ir_module *incomplete = make_module(
        ELFCLASS64, ELFDATA2LSB, false
    );

    check("Missing imported symbol record",
          incomplete,
          UEEC_IR_INVALID_ELF_METADATA,
          UEEC_IR_VALIDATION_MODULE,
          SIZE_MAX, 0);

    /* Test-only metadata fault injection. */

    const ueec_ir_section *table =
        ueec_ir_module_find_section(module, 4);

    ueec_ir_section_desc *table_desc =
        (ueec_ir_section_desc *)
        ueec_ir_section_get_desc(table);

    ueec_ir_section_desc saved_table =
        *table_desc;

    table_desc->source_entry_size = 16;

    bad_table("Incorrect symbol entry size", module);

    *table_desc = saved_table;

    table_desc->source_info = 0;

    bad_table("Invalid first nonlocal index", module);

    *table_desc = saved_table;

    table_desc->source_link = 1;

    bad_table("Symbol table linked to non-string section",
              module);

    *table_desc = saved_table;

    ueec_ir_symbol_desc *null_symbol =
        (ueec_ir_symbol_desc *)
        ueec_ir_symbol_get_desc(
            ueec_ir_module_find_symbol(module, 1)
        );

    ueec_ir_symbol_desc saved_null =
        *null_symbol;

    null_symbol->source_index = 2;

    check("Source symbol index beyond table",
          module,
          UEEC_IR_INVALID_ELF_METADATA,
          UEEC_IR_VALIDATION_SYMBOL,
          0, 1);

    *null_symbol = saved_null;

    const ueec_ir_symbol *symbol =
        ueec_ir_module_find_symbol(module, 2);

    ueec_ir_symbol_desc *desc =
        (ueec_ir_symbol_desc *)
        ueec_ir_symbol_get_desc(symbol);

    ueec_ir_symbol_desc saved = *desc;

    desc->value = 5;

    bad_symbol("Raw symbol value mismatch", module);

    *desc = saved;

    desc->size = 5;

    bad_symbol("Raw symbol size mismatch", module);

    *desc = saved;

    desc->source_info = 0x22;

    bad_symbol("Raw symbol info mismatch", module);

    *desc = saved;

    desc->source_other = 0x80;

    bad_symbol("Raw symbol other mismatch", module);

    *desc = saved;

    desc->source_name_offset = 2;

    bad_symbol("Raw symbol name offset mismatch", module);

    *desc = saved;

    desc->binding = UEEC_IR_SYMBOL_BIND_WEAK;

    bad_symbol("Normalized binding mismatch", module);

    *desc = saved;

    desc->type = UEEC_IR_SYMBOL_TYPE_OBJECT;

    bad_symbol("Normalized type mismatch", module);

    *desc = saved;

    desc->visibility = UEEC_IR_SYMBOL_VIS_HIDDEN;

    bad_symbol("Normalized visibility mismatch", module);

    *desc = saved;

    desc->state = UEEC_IR_SYMBOL_ABSOLUTE;
    desc->section_id = 0;

    bad_symbol("Normalized state mismatch", module);

    *desc = saved;

    ueec_ir_name_view name =
        ueec_ir_symbol_get_name(symbol);

    char *name_data = (char *)name.data;

    name_data[0] = 'X';

    bad_symbol("Imported symbol name mismatch", module);

    name_data[0] = 'f';

    table_desc->source_info = 2;

    bad_symbol("Local and nonlocal partition mismatch",
               module);

    *table_desc = saved_table;

    ueec_ir_payload_view payload;

    require(
        ueec_ir_payload_get(
            ueec_ir_section_get_payload(table),
            &payload
        ) == UEEC_IR_OK
    );

    uint8_t *raw = (uint8_t *)payload.data;

    raw[8] = 1;
    null_symbol->value = 1;

    check("Nonzero ELF null symbol rejected",
          module,
          UEEC_IR_INVALID_ELF_METADATA,
          UEEC_IR_VALIDATION_SYMBOL,
          0, 1);

    raw[8] = 0;
    *null_symbol = saved_null;

    /* Extended symbol section index unsupported. */

    raw[24 + 6] = 0xFF;
    raw[24 + 7] = 0xFF;

    desc->source_section_index = SHN_XINDEX;
    desc->state = UEEC_IR_SYMBOL_RESERVED;
    desc->section_id = 0;

    check("Extended symbol index unsupported",
          module,
          UEEC_IR_UNSUPPORTED_SOURCE,
          UEEC_IR_VALIDATION_SYMBOL,
          1, 2);

    raw[24 + 6] = 1;
    raw[24 + 7] = 0;

    *desc = saved;

    valid("Restored ELF symbol metadata remains valid",
          module);

    ueec_ir_module_destroy(&incomplete);
    ueec_ir_module_destroy(&big32);
    ueec_ir_module_destroy(&big64);
    ueec_ir_module_destroy(&elf32);
    ueec_ir_module_destroy(&module);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}

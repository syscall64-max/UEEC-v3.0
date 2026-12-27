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
        ueec_ir_validate_elf_module(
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
          4, 5);
}

static void bad_record(
    const char *name,
    const ueec_ir_module *module,
    size_t index,
    uint64_t id
)
{
    check(name, module,
          UEEC_IR_INVALID_ELF_METADATA,
          UEEC_IR_VALIDATION_RELOCATION,
          index, id);
}

static ueec_ir_module *make_module(
    uint8_t elf_class,
    uint8_t encoding,
    bool explicit_addend,
    size_t record_count,
    size_t imported_count
)
{
    require(record_count <= 2);
    require(imported_count <= record_count);

    bool elf64 = elf_class == ELFCLASS64;
    bool little = encoding == ELFDATA2LSB;

    size_t symbol_size = elf64 ? 24 : 16;

    size_t width = elf64 ? 8 : 4;

    size_t relocation_size =
        width * (explicit_addend ? 3 : 2);

    uint16_t machine =
        elf64
        ? (little ? EM_X86_64 : EM_AARCH64)
        : (little ? EM_386 : EM_ARM);

    uint32_t relocation_type =
        elf64
        ? (little ? R_X86_64_PC32 : R_AARCH64_CALL26)
        : (little ? R_386_PC32 : R_ARM_CALL);

    const ueec_ir_target target = {
        .data_endian = little
            ? UEEC_IR_ENDIAN_LITTLE
            : UEEC_IR_ENDIAN_BIG
    };

    const ueec_ir_source source = {
        .format = UEEC_IR_SOURCE_ELF,
        .file_size = 640,

        .elf = {
            .elf_class = elf_class,
            .encoding = encoding,
            .ident_version = EV_CURRENT,
            .object_type = ET_REL,
            .machine = machine,
            .header_version = EV_CURRENT,
            .section_table_offset = 256,
            .section_count = 5,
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
        raw_symbols + symbol_size;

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

    uint8_t raw_relocations[48] = {0};

    uint64_t first_info =
        elf64
        ? (UINT64_C(1) << 32) | relocation_type
        : (UINT64_C(1) << 8) | relocation_type;

    if (record_count != 0) {

        write_uint(
            raw_relocations,
            width, 8, little
        );

        write_uint(
            raw_relocations + width,
            width, first_info, little
        );

        if (explicit_addend)

            write_uint(
                raw_relocations + 2 * width,
                width, UINT64_MAX - 3, little
            );
    }

    if (record_count == 2)

        write_uint(
            raw_relocations + relocation_size,
            width, 8, little
        );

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
        128, symbol_size, 2, 1,
        raw_symbols, symbol_size * 2
    );

    add_section(
        module, 5,
        explicit_addend ? SHT_RELA : SHT_REL,
        SHF_INFO_LINK,
        192, relocation_size, 3, 1,
        raw_relocations,
        relocation_size * record_count
    );

    add_symbol(module, 0);
    add_symbol(module, 1);

    for (size_t i = 0;
         i < imported_count;
         ++i) {

        const ueec_ir_relocation_desc desc = {
            .id = i + 1,

            .table_section_id = 5,
            .source_table_index = 4,
            .source_index = i,

            .target_section_id = 2,
            .source_target_section_index = 1,

            .symbol_table_section_id = 4,
            .source_symbol_table_index = 3,

            .symbol_id = i == 0 ? 2 : 1,
            .source_symbol_index = i == 0 ? 1 : 0,

            .offset = 8,

            .source_namespace = {
                .format = UEEC_IR_SOURCE_ELF,
                .machine = machine,
                .object_class = elf_class,
                .encoding = encoding
            },

            .type =
                i == 0 ? relocation_type : 0,

            .field_size = 0,

            .addend_kind =
                explicit_addend
                ? UEEC_IR_RELOC_ADDEND_EXPLICIT
                : UEEC_IR_RELOC_ADDEND_IMPLICIT,

            .addend =
                explicit_addend && i == 0 ? -4 : 0,

            .source_info = i == 0 ? first_info : 0
        };

        ueec_ir_relocation *relocation = NULL;

        require(
            ueec_ir_relocation_create(
                &desc, &relocation
            ) == UEEC_IR_OK
        );

        require(
            ueec_ir_module_add_relocation(
                module, &relocation
            ) == UEEC_IR_OK
        );
    }

    return module;
}

static ueec_ir_section_desc *mutable_table(
    ueec_ir_module *module
)
{
    return (ueec_ir_section_desc *)
        ueec_ir_section_get_desc(
            ueec_ir_module_find_section(module, 5)
        );
}

static ueec_ir_relocation_desc *mutable_record(
    ueec_ir_module *module,
    uint64_t id
)
{
    return (ueec_ir_relocation_desc *)
        ueec_ir_relocation_get_desc(
            ueec_ir_module_find_relocation(
                module, id
            )
        );
}

static uint8_t *mutable_payload(
    ueec_ir_module *module
)
{
    ueec_ir_payload_view view;

    require(
        ueec_ir_payload_get(
            ueec_ir_section_get_payload(
                ueec_ir_module_find_section(
                    module, 5
                )
            ),
            &view
        ) == UEEC_IR_OK
    );

    return (uint8_t *)view.data;
}

int main(void)
{
    const struct {
        uint8_t elf_class;
        uint8_t encoding;
        bool explicit_addend;
        const char *name;
    } profiles[] = {
        {ELFCLASS64, ELFDATA2LSB, true,
         "ELF64 LE RELA"},

        {ELFCLASS64, ELFDATA2LSB, false,
         "ELF64 LE REL"},

        {ELFCLASS64, ELFDATA2MSB, true,
         "ELF64 BE RELA"},

        {ELFCLASS64, ELFDATA2MSB, false,
         "ELF64 BE REL"},

        {ELFCLASS32, ELFDATA2LSB, true,
         "ELF32 LE RELA"},

        {ELFCLASS32, ELFDATA2LSB, false,
         "ELF32 LE REL"},

        {ELFCLASS32, ELFDATA2MSB, true,
         "ELF32 BE RELA"},

        {ELFCLASS32, ELFDATA2MSB, false,
         "ELF32 BE REL"}
    };

    ueec_ir_module *modules[8];

    for (size_t i = 0; i < 8; ++i) {

        modules[i] = make_module(
            profiles[i].elf_class,
            profiles[i].encoding,
            profiles[i].explicit_addend,
            2, 2
        );

        valid(profiles[i].name, modules[i]);
    }

    ueec_ir_module *module = modules[0];

    ueec_ir_module *empty = make_module(
        ELFCLASS64, ELFDATA2LSB,
        true, 0, 0
    );

    valid("Empty relocation table accepted", empty);

    check("NULL module rejected",
          NULL,
          UEEC_IR_INVALID_ARGUMENT,
          UEEC_IR_VALIDATION_MODULE,
          SIZE_MAX, 0);

    report("Optional validation diagnostic",
           ueec_ir_validate_elf_module(module, NULL)
               == UEEC_IR_OK);

    ueec_ir_module *incomplete = make_module(
        ELFCLASS64, ELFDATA2LSB,
        true, 2, 1
    );

    check("Missing imported relocation record",
          incomplete,
          UEEC_IR_INVALID_ELF_METADATA,
          UEEC_IR_VALIDATION_MODULE,
          SIZE_MAX, 0);

    /* Test-only metadata fault injection. */

    ueec_ir_section_desc *table =
        mutable_table(module);

    ueec_ir_section_desc saved_table = *table;

    table->source_entry_size = 16;

    bad_table("Incorrect RELA entry size", module);

    *table = saved_table;

    ueec_ir_section_desc *empty_table =
        mutable_table(empty);

    ueec_ir_section_desc saved_empty =
        *empty_table;

    empty_table->source_link = 1;

    bad_table("Invalid relocation symbol table type",
              empty);

    *empty_table = saved_empty;

    empty_table->source_info = 0;

    bad_table("Invalid relocation target index",
              empty);

    *empty_table = saved_empty;

    ueec_ir_relocation_desc *second =
        mutable_record(module, 2);

    ueec_ir_relocation_desc saved_second =
        *second;

    second->source_index = 2;

    bad_record("Source relocation index beyond table",
               module, 1, 2);

    *second = saved_second;

    ueec_ir_relocation_desc *first =
        mutable_record(module, 1);

    ueec_ir_relocation_desc saved = *first;

    first->type = 0;

    bad_record("Raw relocation type mismatch",
               module, 0, 1);

    *first = saved;

    first->source_info ^= UINT64_C(1);

    bad_record("Raw relocation info mismatch",
               module, 0, 1);

    *first = saved;

    first->offset = 9;

    bad_record("Raw relocation offset mismatch",
               module, 0, 1);

    *first = saved;

    first->addend = -5;

    bad_record("Explicit addend mismatch",
               module, 0, 1);

    *first = saved;

    first->addend_kind =
        UEEC_IR_RELOC_ADDEND_IMPLICIT;

    first->addend = 0;

    bad_record("RELA represented as REL",
               module, 0, 1);

    *first = saved;

    ueec_ir_relocation_desc *rel =
        mutable_record(modules[5], 1);

    ueec_ir_relocation_desc saved_rel = *rel;

    rel->addend_kind =
        UEEC_IR_RELOC_ADDEND_EXPLICIT;

    bad_record("REL represented as RELA",
               modules[5], 0, 1);

    *rel = saved_rel;

    uint8_t *raw64 =
        mutable_payload(module);

    raw64[0] ^= 1;

    bad_record("Modified relocation payload detected",
               module, 0, 1);

    raw64[0] ^= 1;

    first->symbol_id = 1;
    first->source_symbol_index = 0;

    bad_record("Raw referenced symbol mismatch",
               module, 0, 1);

    *first = saved;

    /* Signed addend boundaries. */

    first->addend = INT64_MIN;

    write_uint(
        raw64 + 16, 8,
        (uint64_t)INT64_MIN, true
    );

    valid("Minimum ELF64 signed addend", module);

    first->addend = INT64_MAX;

    write_uint(
        raw64 + 16, 8,
        (uint64_t)INT64_MAX, true
    );

    valid("Maximum ELF64 signed addend", module);

    *first = saved;

    write_uint(
        raw64 + 16, 8,
        (uint64_t)saved.addend, true
    );

    ueec_ir_relocation_desc *rela32 =
        mutable_record(modules[4], 1);

    ueec_ir_relocation_desc saved_rela32 =
        *rela32;

    uint8_t *raw32 =
        mutable_payload(modules[4]);

    rela32->addend = INT32_MIN;

    write_uint(
        raw32 + 8, 4,
        (uint32_t)INT32_MIN, true
    );

    valid("Minimum ELF32 signed addend", modules[4]);

    rela32->addend = INT32_MAX;

    write_uint(
        raw32 + 8, 4,
        (uint32_t)INT32_MAX, true
    );

    valid("Maximum ELF32 signed addend", modules[4]);

    *rela32 = saved_rela32;

    write_uint(
        raw32 + 8, 4,
        (uint32_t)saved_rela32.addend, true
    );

    report("Restored ELF relocation metadata is valid",
           ueec_ir_validate_elf_module(
               module, NULL
           ) == UEEC_IR_OK &&
           ueec_ir_validate_elf_module(
               modules[4], NULL
           ) == UEEC_IR_OK);

    ueec_ir_module_destroy(&incomplete);
    ueec_ir_module_destroy(&empty);

    for (size_t i = 0; i < 8; ++i)
        ueec_ir_module_destroy(&modules[i]);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}

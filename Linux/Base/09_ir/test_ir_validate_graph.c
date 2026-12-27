#include "ir_validate.h"

#include <elf.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-46s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static void require(bool condition)
{
    if (!condition) {
        fprintf(stderr, "Test setup failed\n");
        exit(EXIT_FAILURE);
    }
}

static void add_section(
    ueec_ir_module *module,
    uint64_t id,
    uint64_t source_index,
    ueec_ir_section_kind kind,
    uint32_t type,
    uint32_t link,
    uint32_t info
)
{
    const uint8_t bytes[32] = {0};

    ueec_ir_payload *payload = NULL;
    ueec_ir_section *section = NULL;

    const ueec_ir_section_desc desc = {
        .id = id,
        .source_index = source_index,
        .kind = kind,
        .alignment = 1,
        .source_type = type,
        .source_link = link,
        .source_info = info
    };

    ueec_ir_payload_kind payload_kind =
        UEEC_IR_PAYLOAD_FILE;

    const uint8_t *data = NULL;

    size_t file_size = 0;
    uint64_t logical_size = 0;

    if (kind == UEEC_IR_SECTION_INACTIVE) {

        payload_kind = UEEC_IR_PAYLOAD_NONE;

    } else if (kind == UEEC_IR_SECTION_CODE) {

        data = bytes;
        file_size = sizeof(bytes);
        logical_size = sizeof(bytes);

    } else if (kind == UEEC_IR_SECTION_BSS) {

        payload_kind = UEEC_IR_PAYLOAD_ZERO_FILL;
        logical_size = 64;
    }

    require(
        ueec_ir_payload_create(
            payload_kind, data,
            file_size, logical_size,
            &payload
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
    uint64_t id,
    uint64_t table_id,
    uint64_t source_table,
    uint64_t source_index
)
{
    const ueec_ir_symbol_desc desc = {
        .id = id,
        .table_section_id = table_id,
        .source_table_index = source_table,
        .source_index = source_index,
        .state = UEEC_IR_SYMBOL_UNDEFINED,
        .binding = UEEC_IR_SYMBOL_BIND_GLOBAL
    };

    ueec_ir_symbol *symbol = NULL;

    require(
        ueec_ir_symbol_create(
            &desc, NULL, 0, &symbol
        ) == UEEC_IR_OK
    );

    require(
        ueec_ir_module_add_symbol(
            module, &symbol
        ) == UEEC_IR_OK
    );
}

static ueec_ir_module *make_module(void)
{
    const ueec_ir_target target = {
        .isa = UEEC_IR_ISA_X86_64,
        .data_endian = UEEC_IR_ENDIAN_LITTLE
    };

    const ueec_ir_source source = {
        .format = UEEC_IR_SOURCE_ELF,
        .file_size = 1024,
        .elf = {
            .elf_class = ELFCLASS64,
            .encoding = ELFDATA2LSB,
            .ident_version = EV_CURRENT,
            .object_type = ET_REL,
            .machine = EM_X86_64,
            .header_version = EV_CURRENT
        }
    };

    ueec_ir_module *module = NULL;

    require(
        ueec_ir_module_create(
            &target, &source,
            NULL, 0, &module
        ) == UEEC_IR_OK
    );

    add_section(module, 1, 0,
                UEEC_IR_SECTION_INACTIVE,
                SHT_NULL, 0, 0);

    add_section(module, 2, 1,
                UEEC_IR_SECTION_CODE,
                SHT_PROGBITS, 0, 0);

    add_section(module, 3, 2,
                UEEC_IR_SECTION_BSS,
                SHT_NOBITS, 0, 0);

    add_section(module, 4, 3,
                UEEC_IR_SECTION_METADATA,
                SHT_RELA, 5, 1);

    add_section(module, 6, 5,
                UEEC_IR_SECTION_METADATA,
                SHT_SYMTAB, 0, 0);

    add_section(module, 7, 6,
                UEEC_IR_SECTION_METADATA,
                SHT_SYMTAB, 0, 0);

    add_section(module, 9, 8,
                UEEC_IR_SECTION_METADATA,
                SHT_RELA, 5, 1);

    add_section(module, 10, 9,
                UEEC_IR_SECTION_METADATA,
                SHT_RELA, 5, 2);

    add_section(module, 12, 11,
                UEEC_IR_SECTION_METADATA,
                SHT_RELA, 5, 0);

    add_symbol(module, 1, 6, 5, 0);
    add_symbol(module, 7, 6, 5, 3);
    add_symbol(module, 8, 7, 6, 3);

    return module;
}

static ueec_ir_relocation *make_relocation(
    const ueec_ir_relocation_desc *desc
)
{
    ueec_ir_relocation *relocation = NULL;

    require(
        ueec_ir_relocation_create(
            desc, &relocation
        ) == UEEC_IR_OK
    );

    return relocation;
}

static bool check_add(
    ueec_ir_module *module,
    ueec_ir_relocation **relocation,
    ueec_ir_status expected
)
{
    ueec_ir_relocation *original = *relocation;

    ueec_ir_status status =
        ueec_ir_module_add_relocation(
            module, relocation
        );

    return status == expected &&
        (expected == UEEC_IR_OK
            ? *relocation == NULL
            : *relocation == original);
}

static bool try_add(
    ueec_ir_module *module,
    const ueec_ir_relocation_desc *desc,
    ueec_ir_status expected
)
{
    ueec_ir_relocation *relocation =
        make_relocation(desc);

    bool ok = check_add(
        module, &relocation, expected
    );

    ueec_ir_relocation_destroy(&relocation);

    return ok;
}

static void validate(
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
        ueec_ir_validate_module(
            module, &result
        );

    report(name,
           status == expected &&
           result.status == expected &&
           result.entity == entity &&
           result.index == index &&
           result.id == id);
}

int main(void)
{
    validate("NULL module rejected",
             NULL,
             UEEC_IR_INVALID_ARGUMENT,
             UEEC_IR_VALIDATION_MODULE,
             SIZE_MAX, 0);

    ueec_ir_module *module = make_module();

    validate("Valid graph without relocations",
             module,
             UEEC_IR_OK,
             UEEC_IR_VALIDATION_NONE,
             SIZE_MAX, 0);

    const ueec_ir_symbol_desc named_desc = {
        .id = 9,
        .table_section_id = 6,
        .source_table_index = 5,
        .source_index = 4,
        .state = UEEC_IR_SYMBOL_SECTION_RELATIVE,
        .binding = UEEC_IR_SYMBOL_BIND_GLOBAL,
        .type = UEEC_IR_SYMBOL_TYPE_FUNC,
        .section_id = 2,
        .source_section_index = 1
    };

    ueec_ir_symbol *named_symbol = NULL;

    require(
        ueec_ir_symbol_create(
            &named_desc,
            "function", 8,
            &named_symbol
        ) == UEEC_IR_OK
    );

    require(
        ueec_ir_module_add_symbol(
            module, &named_symbol
        ) == UEEC_IR_OK
    );

    const ueec_ir_relocation_desc base = {
        .id = 1,
        .table_section_id = 4,
        .source_table_index = 3,
        .source_index = 0,

        .target_section_id = 2,
        .source_target_section_index = 1,

        .symbol_table_section_id = 6,
        .source_symbol_table_index = 5,

        .symbol_id = 7,
        .source_symbol_index = 3,

        .offset = 15,

        .source_namespace = {
            .format = UEEC_IR_SOURCE_ELF,
            .machine = EM_X86_64,
            .object_class = ELFCLASS64,
            .encoding = ELFDATA2LSB
        },

        .type = R_X86_64_PLT32,
        .field_size = 4,

        .addend_kind =
            UEEC_IR_RELOC_ADDEND_EXPLICIT,

        .addend = -4,

        .source_info =
            (UINT64_C(3) << 32) |
            R_X86_64_PLT32
    };

    require(
        try_add(module, &base, UEEC_IR_OK)
    );

    ueec_ir_relocation_desc next = base;

    next.id = 2;
    next.source_index = 1;

    require(
        try_add(module, &next, UEEC_IR_OK)
    );

    validate("Complete graph with repeated offset",
             module,
             UEEC_IR_OK,
             UEEC_IR_VALIDATION_NONE,
             SIZE_MAX, 0);

    report("Optional diagnostic",
           ueec_ir_validate_module(module, NULL)
               == UEEC_IR_OK);

    /*
     * Test-only metadata fault injection.
     * Restore every modified descriptor.
     */

    ueec_ir_section_desc *section =
        (ueec_ir_section_desc *)
        ueec_ir_section_get_desc(
            ueec_ir_module_find_section(module, 2)
        );

    uint64_t saved_alignment = section->alignment;

    section->alignment = 3;

    validate("Section diagnostic propagated",
             module,
             UEEC_IR_INVALID_SECTION,
             UEEC_IR_VALIDATION_SECTION,
             1, 2);

    section->alignment = saved_alignment;

    ueec_ir_symbol_desc *symbol =
        (ueec_ir_symbol_desc *)
        ueec_ir_symbol_get_desc(
            ueec_ir_module_find_symbol(module, 7)
        );

    ueec_ir_symbol_desc saved_symbol = *symbol;

    symbol->id = 0;

    validate("Zero symbol ID detected",
             module,
             UEEC_IR_INVALID_SYMBOL,
             UEEC_IR_VALIDATION_SYMBOL,
             1, 0);

    *symbol = saved_symbol;

    symbol->id = 1;

    validate("Duplicate symbol ID detected",
             module,
             UEEC_IR_DUPLICATE_SYMBOL,
             UEEC_IR_VALIDATION_SYMBOL,
             1, 1);

    *symbol = saved_symbol;

    symbol->source_index = 0;

    validate("Duplicate source symbol identity",
             module,
             UEEC_IR_DUPLICATE_SYMBOL,
             UEEC_IR_VALIDATION_SYMBOL,
             1, 7);

    *symbol = saved_symbol;

    symbol->state = (ueec_ir_symbol_state)999;

    validate("Invalid symbol state detected",
             module,
             UEEC_IR_INVALID_SYMBOL,
             UEEC_IR_VALIDATION_SYMBOL,
             1, 7);

    *symbol = saved_symbol;

    symbol->binding = (ueec_ir_symbol_binding)999;

    validate("Invalid symbol binding detected",
             module,
             UEEC_IR_INVALID_SYMBOL,
             UEEC_IR_VALIDATION_SYMBOL,
             1, 7);

    *symbol = saved_symbol;

    symbol->type = (ueec_ir_symbol_type)999;

    validate("Invalid symbol type detected",
             module,
             UEEC_IR_INVALID_SYMBOL,
             UEEC_IR_VALIDATION_SYMBOL,
             1, 7);

    *symbol = saved_symbol;

    symbol->visibility =
        (ueec_ir_symbol_visibility)999;

    validate("Invalid symbol visibility detected",
             module,
             UEEC_IR_INVALID_SYMBOL,
             UEEC_IR_VALIDATION_SYMBOL,
             1, 7);

    *symbol = saved_symbol;

    symbol->table_section_id = 99;

    validate("Missing symbol table detected",
             module,
             UEEC_IR_INVALID_SYMBOL_REFERENCE,
             UEEC_IR_VALIDATION_SYMBOL,
             1, 7);

    *symbol = saved_symbol;

    symbol->source_table_index = 99;

    validate("Symbol table source mismatch detected",
             module,
             UEEC_IR_INVALID_SYMBOL_REFERENCE,
             UEEC_IR_VALIDATION_SYMBOL,
             1, 7);

    *symbol = saved_symbol;

    symbol->section_id = 2;

    validate("Undefined symbol with definition section",
             module,
             UEEC_IR_INVALID_SYMBOL,
             UEEC_IR_VALIDATION_SYMBOL,
             1, 7);

    *symbol = saved_symbol;

    ueec_ir_symbol_desc *definition =
        (ueec_ir_symbol_desc *)
        ueec_ir_symbol_get_desc(
            ueec_ir_module_find_symbol(module, 9)
        );

    ueec_ir_symbol_desc saved_definition =
        *definition;

    definition->section_id = 99;

    validate("Missing definition section detected",
             module,
             UEEC_IR_INVALID_SYMBOL_REFERENCE,
             UEEC_IR_VALIDATION_SYMBOL,
             3, 9);

    *definition = saved_definition;

    definition->source_section_index = 99;

    validate("Definition source mismatch detected",
             module,
             UEEC_IR_INVALID_SYMBOL_REFERENCE,
             UEEC_IR_VALIDATION_SYMBOL,
             3, 9);

    *definition = saved_definition;

    ueec_ir_name_view name =
        ueec_ir_symbol_get_name(
            ueec_ir_module_find_symbol(module, 9)
        );

    char *name_data = (char *)name.data;

    name_data[name.length] = 'X';

    validate("Invalid symbol name termination",
             module,
             UEEC_IR_INVALID_SYMBOL,
             UEEC_IR_VALIDATION_SYMBOL,
             3, 9);

    name_data[name.length] = '\0';

    /* Relocation metadata fault injection. */

    ueec_ir_relocation_desc *relocation =
        (ueec_ir_relocation_desc *)
        ueec_ir_relocation_get_desc(
            ueec_ir_module_find_relocation(module, 2)
        );

    ueec_ir_relocation_desc saved_relocation =
        *relocation;

    relocation->id = 0;

    validate("Zero relocation ID detected",
             module,
             UEEC_IR_INVALID_RELOCATION,
             UEEC_IR_VALIDATION_RELOCATION,
             1, 0);

    *relocation = saved_relocation;

    relocation->id = 1;

    validate("Duplicate relocation ID detected",
             module,
             UEEC_IR_DUPLICATE_RELOCATION,
             UEEC_IR_VALIDATION_RELOCATION,
             1, 1);

    *relocation = saved_relocation;

    relocation->source_index = 0;

    validate("Duplicate source relocation identity",
             module,
             UEEC_IR_DUPLICATE_RELOCATION,
             UEEC_IR_VALIDATION_RELOCATION,
             1, 2);

    *relocation = saved_relocation;

    relocation->source_namespace.machine = EM_ARM;

    validate("Relocation namespace mismatch",
             module,
             UEEC_IR_INVALID_RELOCATION,
             UEEC_IR_VALIDATION_RELOCATION,
             1, 2);

    *relocation = saved_relocation;

    relocation->addend_kind =
        (ueec_ir_relocation_addend_kind)999;

    validate("Invalid addend representation detected",
             module,
             UEEC_IR_INVALID_RELOCATION,
             UEEC_IR_VALIDATION_RELOCATION,
             1, 2);

    *relocation = saved_relocation;

    relocation->addend_kind =
        UEEC_IR_RELOC_ADDEND_IMPLICIT;

    validate("Nonzero implicit addend detected",
             module,
             UEEC_IR_INVALID_RELOCATION,
             UEEC_IR_VALIDATION_RELOCATION,
             1, 2);

    *relocation = saved_relocation;

    relocation->offset = UINT64_MAX - 1;

    validate("Relocation field offset overflow detected",
             module,
             UEEC_IR_OVERFLOW,
             UEEC_IR_VALIDATION_RELOCATION,
             1, 2);

    *relocation = saved_relocation;

    relocation->table_section_id = 99;

    validate("Missing relocation table detected",
             module,
             UEEC_IR_INVALID_RELOCATION_REFERENCE,
             UEEC_IR_VALIDATION_RELOCATION,
             1, 2);

    *relocation = saved_relocation;

    relocation->target_section_id = 99;

    validate("Missing relocation target detected",
             module,
             UEEC_IR_INVALID_RELOCATION_REFERENCE,
             UEEC_IR_VALIDATION_RELOCATION,
             1, 2);

    *relocation = saved_relocation;

    relocation->symbol_table_section_id = 99;

    validate("Missing relocation symbol table",
             module,
             UEEC_IR_INVALID_RELOCATION_REFERENCE,
             UEEC_IR_VALIDATION_RELOCATION,
             1, 2);

    *relocation = saved_relocation;

    relocation->symbol_id = 99;

    validate("Missing referenced symbol detected",
             module,
             UEEC_IR_INVALID_RELOCATION_REFERENCE,
             UEEC_IR_VALIDATION_RELOCATION,
             1, 2);

    *relocation = saved_relocation;

    relocation->source_symbol_index = 99;

    validate("Referenced source symbol mismatch",
             module,
             UEEC_IR_INVALID_RELOCATION_REFERENCE,
             UEEC_IR_VALIDATION_RELOCATION,
             1, 2);

    *relocation = saved_relocation;

    relocation->offset = 33;

    validate("Relocation offset beyond section",
             module,
             UEEC_IR_INVALID_RELOCATION_RANGE,
             UEEC_IR_VALIDATION_RELOCATION,
             1, 2);

    *relocation = saved_relocation;

    relocation->offset = 29;

    validate("Relocation field exceeds section",
             module,
             UEEC_IR_INVALID_RELOCATION_RANGE,
             UEEC_IR_VALIDATION_RELOCATION,
             1, 2);

    *relocation = saved_relocation;

    validate("Restored complete graph is valid",
             module,
             UEEC_IR_OK,
             UEEC_IR_VALIDATION_NONE,
             SIZE_MAX, 0);

    ueec_ir_module_destroy(&module);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}

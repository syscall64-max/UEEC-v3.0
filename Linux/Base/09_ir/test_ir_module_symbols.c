#include "ir_module.h"

#include <elf.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-44s %s\n",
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
    uint32_t source_type
)
{
    ueec_ir_payload *payload = NULL;
    ueec_ir_section *section = NULL;

    const ueec_ir_section_desc desc = {
        .id = id,
        .source_index = source_index,
        .kind = kind,
        .alignment = 1,
        .source_type = source_type
    };

    ueec_ir_payload_kind payload_kind =
        kind == UEEC_IR_SECTION_INACTIVE
        ? UEEC_IR_PAYLOAD_NONE
        : UEEC_IR_PAYLOAD_FILE;

    require(
        ueec_ir_payload_create(
            payload_kind, NULL, 0, 0,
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

    add_section(
        module, 1, 0,
        UEEC_IR_SECTION_INACTIVE,
        SHT_NULL
    );

    add_section(
        module, 2, 1,
        UEEC_IR_SECTION_CODE,
        SHT_PROGBITS
    );

    add_section(
        module, 5, 4,
        UEEC_IR_SECTION_METADATA,
        SHT_SYMTAB
    );

    add_section(
        module, 8, 7,
        UEEC_IR_SECTION_METADATA,
        SHT_SYMTAB
    );

    return module;
}

static ueec_ir_symbol *make_symbol(
    const ueec_ir_symbol_desc *desc,
    const char *name,
    size_t length
)
{
    ueec_ir_symbol *symbol = NULL;

    require(
        ueec_ir_symbol_create(
            desc, name, length, &symbol
        ) == UEEC_IR_OK
    );

    return symbol;
}

static bool check_add(
    ueec_ir_module *module,
    ueec_ir_symbol **symbol,
    ueec_ir_status expected
)
{
    ueec_ir_symbol *original = *symbol;

    ueec_ir_status status =
        ueec_ir_module_add_symbol(module, symbol);

    return status == expected &&
        (expected == UEEC_IR_OK
            ? *symbol == NULL
            : *symbol == original);
}

static bool try_add(
    ueec_ir_module *module,
    const ueec_ir_symbol_desc *desc,
    const char *name,
    size_t length,
    ueec_ir_status expected
)
{
    ueec_ir_symbol *symbol =
        make_symbol(desc, name, length);

    bool ok = check_add(
        module, &symbol, expected
    );

    ueec_ir_symbol_destroy(&symbol);

    return ok;
}

int main(void)
{
    ueec_ir_module *module = make_module();

    const ueec_ir_symbol_desc base = {
        .id = 1,
        .table_section_id = 5,
        .source_table_index = 4,
        .source_index = 0,
        .state = UEEC_IR_SYMBOL_UNDEFINED,
        .binding = UEEC_IR_SYMBOL_BIND_LOCAL,
        .type = UEEC_IR_SYMBOL_TYPE_NOTYPE,
        .visibility = UEEC_IR_SYMBOL_VIS_DEFAULT
    };

    report("Empty symbol collection",
           ueec_ir_module_symbol_count(module) == 0 &&
           ueec_ir_module_symbol_name_bytes(module) == 0);

    report("NULL module symbol queries",
           ueec_ir_module_symbol_count(NULL) == 0 &&
           ueec_ir_module_symbol_at(NULL, 0) == NULL &&
           ueec_ir_module_find_symbol(NULL, 1) == NULL &&
           ueec_ir_module_find_source_symbol(
               NULL, 4, 0
           ) == NULL &&
           ueec_ir_module_symbol_name_bytes(NULL) == 0);

    ueec_ir_symbol *symbol =
        make_symbol(&base, "", 0);

    report("NULL module rejected",
           check_add(
               NULL, &symbol,
               UEEC_IR_INVALID_ARGUMENT
           ));

    report("NULL symbol slot rejected",
           ueec_ir_module_add_symbol(module, NULL)
               == UEEC_IR_INVALID_ARGUMENT);

    ueec_ir_symbol *empty = NULL;

    report("Empty symbol slot rejected",
           check_add(
               module, &empty,
               UEEC_IR_INVALID_ARGUMENT
           ));

    const ueec_ir_symbol *first = symbol;

    report("First symbol ownership transfer",
           check_add(module, &symbol, UEEC_IR_OK));

    report("IR symbol identifier lookup",
           ueec_ir_module_find_symbol(module, 1)
               == first);

    report("Source symbol index zero lookup",
           ueec_ir_module_find_source_symbol(module, 4, 0)
               == first);

    report("Missing symbol queries",
           ueec_ir_module_symbol_at(module, 1) == NULL &&
           ueec_ir_module_find_symbol(module, 0) == NULL &&
           ueec_ir_module_find_symbol(module, 99) == NULL &&
           ueec_ir_module_find_source_symbol(module, 9, 0)
               == NULL);

    ueec_ir_symbol_desc desc = base;

    desc.id = 2;
    desc.source_index = 1;
    desc.table_section_id = 99;

    report("Missing symbol table section",
           try_add(
               module, &desc, NULL, 0,
               UEEC_IR_INVALID_SYMBOL_REFERENCE
           ));

    desc.table_section_id = 2;
    desc.source_table_index = 1;

    report("Non-metadata symbol table section",
           try_add(
               module, &desc, NULL, 0,
               UEEC_IR_INVALID_SYMBOL_REFERENCE
           ));

    desc.table_section_id = 5;
    desc.source_table_index = 99;

    report("Source table index mismatch",
           try_add(
               module, &desc, NULL, 0,
               UEEC_IR_INVALID_SYMBOL_REFERENCE
           ));

    desc.source_table_index = 4;
    desc.state = UEEC_IR_SYMBOL_SECTION_RELATIVE;
    desc.section_id = 99;

    report("Missing definition section",
           try_add(
               module, &desc, NULL, 0,
               UEEC_IR_INVALID_SYMBOL_REFERENCE
           ));

    desc.section_id = 1;
    desc.source_section_index = 0;

    report("Inactive definition section",
           try_add(
               module, &desc, NULL, 0,
               UEEC_IR_INVALID_SYMBOL_REFERENCE
           ));

    desc.section_id = 2;
    desc.source_section_index = 99;

    report("Definition source index mismatch",
           try_add(
               module, &desc, NULL, 0,
               UEEC_IR_INVALID_SYMBOL_REFERENCE
           ));

    desc.source_section_index = 1;

    report("Valid section-relative definition",
           try_add(
               module, &desc, "shared", 6,
               UEEC_IR_OK
           ));

    desc = base;
    desc.source_index = 2;

    report("Duplicate IR symbol identifier",
           try_add(
               module, &desc, NULL, 0,
               UEEC_IR_DUPLICATE_SYMBOL
           ));

    desc = base;
    desc.id = 3;

    report("Duplicate source symbol identity",
           try_add(
               module, &desc, NULL, 0,
               UEEC_IR_DUPLICATE_SYMBOL
           ));

    report("Failed additions preserve collection",
           ueec_ir_module_symbol_count(module) == 2 &&
           ueec_ir_module_symbol_name_bytes(module) == 8);

    desc.table_section_id = 8;
    desc.source_table_index = 7;

    report("Same source index in another table",
           try_add(
               module, &desc, "shared", 6,
               UEEC_IR_OK
           ));

    const ueec_ir_symbol *second =
        ueec_ir_module_find_symbol(module, 2);

    const ueec_ir_symbol *third =
        ueec_ir_module_find_symbol(module, 3);

    ueec_ir_name_view a =
        ueec_ir_symbol_get_name(second);

    ueec_ir_name_view b =
        ueec_ir_symbol_get_name(third);

    report("Repeated symbol name accepted",
           second && third &&
           second != third &&
           a.data && b.data &&
           a.length == 6 && b.length == 6 &&
           memcmp(a.data, b.data, 6) == 0);

    report("Symbol insertion order",
           ueec_ir_module_symbol_at(module, 0) == first &&
           ueec_ir_module_symbol_at(module, 1) == second &&
           ueec_ir_module_symbol_at(module, 2) == third);

    bool growth = true;

    for (uint64_t i = 0; i < 20; ++i) {

        desc = base;
        desc.id = i + 4;
        desc.source_index = i + 2;

        if (!try_add(
                module, &desc,
                "x", 1, UEEC_IR_OK
            ))
            growth = false;
    }

    report("Dynamic symbol collection growth",
           growth &&
           ueec_ir_module_symbol_count(module) == 23);

    report("Symbol pointer stability after growth",
           ueec_ir_module_find_symbol(module, 1) == first &&
           ueec_ir_module_find_symbol(module, 2) == second &&
           ueec_ir_module_find_symbol(module, 3) == third);

    report("Symbol name memory accounting",
           ueec_ir_module_symbol_name_bytes(module) == 55);

    /* Aggregate symbol-name memory boundary. */

    ueec_ir_module *limited = make_module();

    char name[4096];

    memset(name, 'A', sizeof(name));

    const size_t name_count =
        UEEC_IR_MAX_MODULE_SYMBOL_NAME_BYTES /
        sizeof(name);

    bool complete = true;

    for (size_t i = 0; i < name_count; ++i) {

        desc = base;
        desc.id = (uint64_t)i + 1;
        desc.source_index = i;

        if (!try_add(
                limited, &desc,
                name, sizeof(name) - 1,
                UEEC_IR_OK
            ))
            complete = false;
    }

    report("Maximum symbol name memory accepted",
           complete &&
           ueec_ir_module_symbol_name_bytes(limited) ==
               UEEC_IR_MAX_MODULE_SYMBOL_NAME_BYTES);

    desc = base;
    desc.id = (uint64_t)name_count + 1;
    desc.source_index = name_count;

    report("Symbol name memory limit enforced",
           try_add(
               limited, &desc, "", 0,
               UEEC_IR_LIMIT_EXCEEDED
           ));

    report("Absent name accepted at memory limit",
           try_add(
               limited, &desc, NULL, 0,
               UEEC_IR_OK
           ));

    /* Symbol collection count boundary. */

    complete = true;

    for (size_t i = name_count + 1;
         i < UEEC_IR_MAX_SYMBOLS;
         ++i) {

        desc = base;
        desc.id = (uint64_t)i + 1;
        desc.source_index = i;

        if (!try_add(
                limited, &desc, NULL, 0,
                UEEC_IR_OK
            ))
            complete = false;
    }

    report("Maximum symbol count accepted",
           complete &&
           ueec_ir_module_symbol_count(limited)
               == UEEC_IR_MAX_SYMBOLS);

    desc = base;
    desc.id = (uint64_t)UEEC_IR_MAX_SYMBOLS + 1;
    desc.source_index = UEEC_IR_MAX_SYMBOLS;

    report("Symbol count limit enforced",
           try_add(
               limited, &desc, NULL, 0,
               UEEC_IR_LIMIT_EXCEEDED
           ));

    report("Limit rejection preserves collection",
           ueec_ir_module_symbol_count(limited)
               == UEEC_IR_MAX_SYMBOLS &&
           ueec_ir_module_symbol_name_bytes(limited)
               == UEEC_IR_MAX_MODULE_SYMBOL_NAME_BYTES);

    ueec_ir_module_destroy(&limited);
    ueec_ir_module_destroy(&module);

    report("Module destruction clears pointers",
           limited == NULL && module == NULL);

    ueec_ir_module_destroy(&limited);
    ueec_ir_module_destroy(&module);
    ueec_ir_module_destroy(NULL);

    report("Repeated module destruction",
           limited == NULL && module == NULL);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}

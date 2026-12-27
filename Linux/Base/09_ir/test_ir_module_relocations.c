#include "ir_module.h"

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

int main(void)
{
    ueec_ir_module *module = make_module();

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
        .field_size = 0,

        .addend_kind =
            UEEC_IR_RELOC_ADDEND_EXPLICIT,

        .addend = -4,

        .source_info =
            (UINT64_C(3) << 32) |
            R_X86_64_PLT32
    };

    report("Empty relocation collection",
           ueec_ir_module_relocation_count(module) == 0);

    report("NULL relocation collection queries",
           ueec_ir_module_relocation_count(NULL) == 0 &&
           ueec_ir_module_relocation_at(NULL, 0) == NULL &&
           ueec_ir_module_find_relocation(NULL, 1) == NULL &&
           ueec_ir_module_find_source_relocation(
               NULL, 3, 0
           ) == NULL);

    ueec_ir_relocation *relocation =
        make_relocation(&base);

    report("NULL module rejected",
           check_add(
               NULL, &relocation,
               UEEC_IR_INVALID_ARGUMENT
           ));

    report("NULL relocation slot rejected",
           ueec_ir_module_add_relocation(module, NULL)
               == UEEC_IR_INVALID_ARGUMENT);

    ueec_ir_relocation *empty = NULL;

    report("Empty relocation slot rejected",
           check_add(
               module, &empty,
               UEEC_IR_INVALID_ARGUMENT
           ));

    const ueec_ir_relocation *first = relocation;

    report("First relocation ownership transfer",
           check_add(
               module, &relocation, UEEC_IR_OK
           ));

    report("IR relocation identifier lookup",
           ueec_ir_module_find_relocation(module, 1)
               == first);

    report("Source relocation identity lookup",
           ueec_ir_module_find_source_relocation(
               module, 3, 0
           ) == first);

    report("Missing relocation queries",
           ueec_ir_module_relocation_at(module, 1)
               == NULL &&
           ueec_ir_module_find_relocation(module, 0)
               == NULL &&
           ueec_ir_module_find_relocation(module, 99)
               == NULL &&
           ueec_ir_module_find_source_relocation(
               module, 99, 0
           ) == NULL);

    ueec_ir_relocation_desc next = base;

    next.id = 2;
    next.source_index = 1;

    ueec_ir_relocation_desc desc = next;

    desc.table_section_id = 99;

    report("Missing relocation table",
           try_add(
               module, &desc,
               UEEC_IR_INVALID_RELOCATION_REFERENCE
           ));

    desc = next;
    desc.table_section_id = 2;
    desc.source_table_index = 1;

    report("Non-metadata relocation table",
           try_add(
               module, &desc,
               UEEC_IR_INVALID_RELOCATION_REFERENCE
           ));

    desc = next;
    desc.source_table_index = 99;

    report("Relocation source table index mismatch",
           try_add(
               module, &desc,
               UEEC_IR_INVALID_RELOCATION_REFERENCE
           ));

    desc = next;
    desc.source_symbol_table_index = 6;

    report("Relocation table link mismatch",
           try_add(
               module, &desc,
               UEEC_IR_INVALID_RELOCATION_REFERENCE
           ));

    desc = next;
    desc.source_target_section_index = 2;

    report("Relocation table target mismatch",
           try_add(
               module, &desc,
               UEEC_IR_INVALID_RELOCATION_REFERENCE
           ));

    desc = next;
    desc.target_section_id = 99;

    report("Missing target section",
           try_add(
               module, &desc,
               UEEC_IR_INVALID_RELOCATION_REFERENCE
           ));

    desc = next;
    desc.table_section_id = 12;
    desc.source_table_index = 11;
    desc.target_section_id = 1;
    desc.source_target_section_index = 0;

    report("Inactive target section",
           try_add(
               module, &desc,
               UEEC_IR_INVALID_RELOCATION_REFERENCE
           ));

    desc = next;
    desc.target_section_id = 3;

    report("Target source index mismatch",
           try_add(
               module, &desc,
               UEEC_IR_INVALID_RELOCATION_REFERENCE
           ));

    desc = next;
    desc.symbol_table_section_id = 99;

    report("Missing symbol table section",
           try_add(
               module, &desc,
               UEEC_IR_INVALID_RELOCATION_REFERENCE
           ));

    desc = next;
    desc.symbol_table_section_id = 7;

    report("Symbol table source index mismatch",
           try_add(
               module, &desc,
               UEEC_IR_INVALID_RELOCATION_REFERENCE
           ));

    desc = next;
    desc.symbol_id = 99;

    report("Missing referenced symbol",
           try_add(
               module, &desc,
               UEEC_IR_INVALID_RELOCATION_REFERENCE
           ));

    desc = next;
    desc.source_symbol_index = 99;

    report("Referenced source symbol mismatch",
           try_add(
               module, &desc,
               UEEC_IR_INVALID_RELOCATION_REFERENCE
           ));

    desc = next;
    desc.symbol_id = 8;

    report("Referenced symbol table mismatch",
           try_add(
               module, &desc,
               UEEC_IR_INVALID_RELOCATION_REFERENCE
           ));

    desc = next;
    desc.source_namespace.machine = EM_AARCH64;

    report("Namespace machine mismatch",
           try_add(
               module, &desc,
               UEEC_IR_INVALID_RELOCATION
           ));

    desc = next;
    desc.source_namespace.object_class = ELFCLASS32;

    report("Namespace ELF class mismatch",
           try_add(
               module, &desc,
               UEEC_IR_INVALID_RELOCATION
           ));

    desc = next;
    desc.source_namespace.encoding = ELFDATA2MSB;

    report("Namespace byte order mismatch",
           try_add(
               module, &desc,
               UEEC_IR_INVALID_RELOCATION
           ));

    desc = next;
    desc.offset = 33;

    report("Offset beyond logical section size",
           try_add(
               module, &desc,
               UEEC_IR_INVALID_RELOCATION_RANGE
           ));

    desc = next;
    desc.offset = 29;
    desc.field_size = 4;

    report("Known field exceeds section boundary",
           try_add(
               module, &desc,
               UEEC_IR_INVALID_RELOCATION_RANGE
           ));

    report("Failed additions preserve collection",
           ueec_ir_module_relocation_count(module) == 1);

    desc = next;
    desc.offset = 28;
    desc.field_size = 4;

    report("Exact field boundary",
           try_add(module, &desc, UEEC_IR_OK));

    desc = next;
    desc.id = 3;
    desc.source_index = 2;
    desc.offset = 32;
    desc.field_size = 0;

    report("Unknown field at section end",
           try_add(module, &desc, UEEC_IR_OK));

    desc = base;
    desc.source_index = 3;

    report("Duplicate IR relocation identifier",
           try_add(
               module, &desc,
               UEEC_IR_DUPLICATE_RELOCATION
           ));

    desc = base;
    desc.id = 4;

    report("Duplicate source relocation identity",
           try_add(
               module, &desc,
               UEEC_IR_DUPLICATE_RELOCATION
           ));

    desc.source_index = 3;

    report("Multiple relocations at same offset",
           try_add(module, &desc, UEEC_IR_OK));

    desc = base;
    desc.id = 5;
    desc.table_section_id = 9;
    desc.source_table_index = 8;

    report("Same record index in another table",
           try_add(module, &desc, UEEC_IR_OK));

    report("Relocation insertion order preserved",
           ueec_ir_module_relocation_at(module, 0)
               == first &&
           ueec_ir_module_relocation_at(module, 4)
               == ueec_ir_module_find_relocation(
                   module, 5
               ));

    desc = base;
    desc.id = 6;
    desc.source_index = 4;
    desc.symbol_id = 1;
    desc.source_symbol_index = 0;
    desc.type = 0;
    desc.source_info = 0;
    desc.offset = 0;

    report("Source null symbol reference preserved",
           try_add(module, &desc, UEEC_IR_OK));

    desc = base;
    desc.id = 7;
    desc.table_section_id = 10;
    desc.source_table_index = 9;
    desc.target_section_id = 3;
    desc.source_target_section_index = 2;
    desc.offset = 60;
    desc.field_size = 4;

    report("ZERO_FILL target logical boundary",
           try_add(module, &desc, UEEC_IR_OK));

    bool growth = true;

    for (uint64_t i = 0; i < 20; ++i) {

        desc = base;
        desc.id = i + 8;
        desc.source_index = i + 5;

        if (!try_add(module, &desc, UEEC_IR_OK))
            growth = false;
    }

    report("Dynamic relocation collection growth",
           growth &&
           ueec_ir_module_relocation_count(module) == 27);

    report("Relocation pointer stability after growth",
           ueec_ir_module_find_relocation(module, 1)
               == first &&
           ueec_ir_module_relocation_at(module, 0)
               == first);

    /* Collection size boundary. */

    ueec_ir_module *limited = make_module();

    bool complete = true;

    for (size_t i = 0;
         i < UEEC_IR_MAX_RELOCATIONS;
         ++i) {

        desc = base;
        desc.id = (uint64_t)i + 1;
        desc.source_index = i;

        if (!try_add(limited, &desc, UEEC_IR_OK))
            complete = false;
    }

    report("Maximum relocation count accepted",
           complete &&
           ueec_ir_module_relocation_count(limited)
               == UEEC_IR_MAX_RELOCATIONS);

    desc = base;
    desc.id = (uint64_t)UEEC_IR_MAX_RELOCATIONS + 1;
    desc.source_index = UEEC_IR_MAX_RELOCATIONS;

    report("Relocation count limit enforced",
           try_add(
               limited, &desc,
               UEEC_IR_LIMIT_EXCEEDED
           ));

    report("Count limit preserves collection",
           ueec_ir_module_relocation_count(limited)
               == UEEC_IR_MAX_RELOCATIONS);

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

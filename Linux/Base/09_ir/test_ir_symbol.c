#include "ir_symbol.h"

#include <stdbool.h>
#include <stdio.h>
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

static void check_named(
    const char *test_name,
    const ueec_ir_symbol_desc *desc,
    const char *name,
    size_t length,
    ueec_ir_status expected
)
{
    ueec_ir_symbol *symbol = NULL;

    ueec_ir_status status =
        ueec_ir_symbol_create(
            desc, name, length, &symbol
        );

    bool ok = status == expected;

    if (expected == UEEC_IR_OK)
        ok = ok && symbol != NULL;
    else
        ok = ok && symbol == NULL;

    report(test_name, ok);

    ueec_ir_symbol_destroy(&symbol);
}

static void check(
    const char *test_name,
    const ueec_ir_symbol_desc *desc,
    ueec_ir_status expected
)
{
    check_named(
        test_name, desc,
        "test", 4, expected
    );
}

int main(void)
{
    const ueec_ir_symbol_desc base = {
        .id = 1,
        .table_section_id = 5,
        .source_table_index = 4,
        .source_index = 2,
        .state = UEEC_IR_SYMBOL_SECTION_RELATIVE,
        .binding = UEEC_IR_SYMBOL_BIND_GLOBAL,
        .type = UEEC_IR_SYMBOL_TYPE_FUNC,
        .visibility = UEEC_IR_SYMBOL_VIS_DEFAULT,
        .section_id = 2,
        .value = 16,
        .size = 24,
        .source_name_offset = 12,
        .source_info = 0x12,
        .source_other = 0x80,
        .source_section_index = 1
    };

    ueec_ir_symbol_desc desc = base;

    check("Section-relative symbol",
          &desc, UEEC_IR_OK);

    desc.state = UEEC_IR_SYMBOL_UNDEFINED;
    desc.section_id = 0;
    desc.source_index = 0;
    desc.value = 0;
    desc.size = 0;
    desc.source_section_index = 0;

    check("Undefined symbol at source index zero",
          &desc, UEEC_IR_OK);

    desc.state = UEEC_IR_SYMBOL_ABSOLUTE;

    check("Absolute symbol",
          &desc, UEEC_IR_OK);

    desc.state = UEEC_IR_SYMBOL_COMMON;
    desc.value = 64;
    desc.size = 128;

    check("Common symbol",
          &desc, UEEC_IR_OK);

    desc.state = UEEC_IR_SYMBOL_RESERVED;

    check("Reserved symbol state",
          &desc, UEEC_IR_OK);

    desc = base;
    desc.binding = UEEC_IR_SYMBOL_BIND_LOCAL;

    check("Local binding",
          &desc, UEEC_IR_OK);

    desc.binding = UEEC_IR_SYMBOL_BIND_WEAK;

    check("Weak binding",
          &desc, UEEC_IR_OK);

    desc.binding = UEEC_IR_SYMBOL_BIND_UNKNOWN;

    check("Unknown binding",
          &desc, UEEC_IR_OK);

    desc.binding = UEEC_IR_SYMBOL_BIND_UNIQUE;

    check("Unique binding representation",
          &desc, UEEC_IR_OK);

    desc = base;
    desc.id = 0;

    check("Zero symbol identifier",
          &desc, UEEC_IR_INVALID_SYMBOL);

    desc = base;
    desc.table_section_id = 0;

    check("Zero symbol table identifier",
          &desc, UEEC_IR_INVALID_SYMBOL);

    desc = base;
    desc.state = (ueec_ir_symbol_state)999;

    check("Invalid symbol state",
          &desc, UEEC_IR_INVALID_SYMBOL);

    desc = base;
    desc.binding = (ueec_ir_symbol_binding)999;

    check("Invalid symbol binding",
          &desc, UEEC_IR_INVALID_SYMBOL);

    desc = base;
    desc.type = (ueec_ir_symbol_type)999;

    check("Invalid symbol type",
          &desc, UEEC_IR_INVALID_SYMBOL);

    desc = base;
    desc.visibility = (ueec_ir_symbol_visibility)999;

    check("Invalid symbol visibility",
          &desc, UEEC_IR_INVALID_SYMBOL);

    desc = base;
    desc.section_id = 0;

    check("Missing definition section",
          &desc, UEEC_IR_INVALID_SYMBOL);

    desc = base;
    desc.state = UEEC_IR_SYMBOL_UNDEFINED;

    check("Undefined symbol with section",
          &desc, UEEC_IR_INVALID_SYMBOL);

    desc.state = UEEC_IR_SYMBOL_ABSOLUTE;

    check("Absolute symbol with section",
          &desc, UEEC_IR_INVALID_SYMBOL);

    desc.state = UEEC_IR_SYMBOL_COMMON;

    check("Common symbol with section",
          &desc, UEEC_IR_INVALID_SYMBOL);

    desc.state = UEEC_IR_SYMBOL_RESERVED;

    check("Reserved symbol with section",
          &desc, UEEC_IR_INVALID_SYMBOL);

    check("NULL descriptor",
          NULL, UEEC_IR_INVALID_ARGUMENT);

    /* Independent memory ownership. */

    desc = base;

    char name[] = "function";

    ueec_ir_symbol *symbol = NULL;

    ueec_ir_status status =
        ueec_ir_symbol_create(
            &desc, name, 8, &symbol
        );

    report("Create owned symbol",
           status == UEEC_IR_OK &&
           symbol != NULL);

    if (!symbol)
        return 1;

    name[0] = 'X';
    desc.value = 999;
    desc.id = 999;

    ueec_ir_name_view view =
        ueec_ir_symbol_get_name(symbol);

    report("Independent name copy",
           view.data &&
           view.length == 8 &&
           memcmp(view.data, "function", 8) == 0 &&
           view.data[8] == '\0');

    const ueec_ir_symbol_desc *stored =
        ueec_ir_symbol_get_desc(symbol);

    report("Independent descriptor copy",
           stored &&
           stored->id == 1 &&
           stored->value == 16 &&
           stored->size == 24);

    report("Source identity preservation",
           stored->table_section_id == 5 &&
           stored->source_table_index == 4 &&
           stored->source_index == 2 &&
           stored->source_section_index == 1);

    report("Raw metadata preservation",
           stored->source_name_offset == 12 &&
           stored->source_info == 0x12 &&
           stored->source_other == 0x80);

    ueec_ir_symbol *original = symbol;

    report("Occupied output rejected",
           ueec_ir_symbol_create(
               &base, "other", 5, &symbol
           ) == UEEC_IR_INVALID_ARGUMENT &&
           symbol == original);

    report("NULL output rejected",
           ueec_ir_symbol_create(
               &base, "test", 4, NULL
           ) == UEEC_IR_INVALID_ARGUMENT);

    view = ueec_ir_symbol_get_name(NULL);

    report("NULL symbol getters",
           ueec_ir_symbol_get_desc(NULL) == NULL &&
           view.data == NULL &&
           view.length == 0);

    ueec_ir_symbol_destroy(&symbol);

    report("Destroy clears symbol pointer",
           symbol == NULL);

    ueec_ir_symbol_destroy(&symbol);
    ueec_ir_symbol_destroy(NULL);

    report("Repeated symbol destruction",
           symbol == NULL);

    /* Name handling. */

    check_named("Absent symbol name",
                &base, NULL, 0,
                UEEC_IR_OK);

    check_named("Empty symbol name",
                &base, "", 0,
                UEEC_IR_OK);

    check_named("NULL name with length",
                &base, NULL, 1,
                UEEC_IR_INVALID_ARGUMENT);

    check_named("Symbol name size overflow",
                &base, "A", SIZE_MAX,
                UEEC_IR_OVERFLOW);

    check_named("Symbol name exceeds limit",
                &base, "A",
                UEEC_IR_MAX_SYMBOL_NAME + 1,
                UEEC_IR_LIMIT_EXCEEDED);

    char maximum_name[UEEC_IR_MAX_SYMBOL_NAME];

    memset(maximum_name, 'A', sizeof(maximum_name));

    check_named("Maximum symbol name",
                &base,
                maximum_name,
                sizeof(maximum_name),
                UEEC_IR_OK);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

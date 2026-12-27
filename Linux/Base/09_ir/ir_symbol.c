#include "ir_symbol.h"

#include <stdlib.h>
#include <string.h>

struct ueec_ir_symbol {

    ueec_ir_symbol_desc desc;

    char *name;
    size_t name_length;

};

ueec_ir_status ueec_ir_symbol_create(
    const ueec_ir_symbol_desc *desc,
    const char *name,
    size_t name_length,
    ueec_ir_symbol **result
)
{
    if (!desc || !result || *result)
        return UEEC_IR_INVALID_ARGUMENT;

    if (!name && name_length != 0)
        return UEEC_IR_INVALID_ARGUMENT;

    if (name_length == SIZE_MAX)
        return UEEC_IR_OVERFLOW;

    if (name_length > UEEC_IR_MAX_SYMBOL_NAME)
        return UEEC_IR_LIMIT_EXCEEDED;

    if (desc->id == 0 ||
        desc->table_section_id == 0)
        return UEEC_IR_INVALID_SYMBOL;

    if ((unsigned)desc->state >
        UEEC_IR_SYMBOL_COMMON)
        return UEEC_IR_INVALID_SYMBOL;

    if ((unsigned)desc->binding >
        UEEC_IR_SYMBOL_BIND_UNIQUE)
        return UEEC_IR_INVALID_SYMBOL;

    if ((unsigned)desc->type >
        UEEC_IR_SYMBOL_TYPE_IFUNC)
        return UEEC_IR_INVALID_SYMBOL;

    if ((unsigned)desc->visibility >
        UEEC_IR_SYMBOL_VIS_PROTECTED)
        return UEEC_IR_INVALID_SYMBOL;

    if (desc->state ==
        UEEC_IR_SYMBOL_SECTION_RELATIVE) {

        if (desc->section_id == 0)
            return UEEC_IR_INVALID_SYMBOL;

    } else {

        if (desc->section_id != 0)
            return UEEC_IR_INVALID_SYMBOL;
    }

    ueec_ir_symbol *symbol =
        malloc(sizeof(*symbol));

    if (!symbol)
        return UEEC_IR_OUT_OF_MEMORY;

    *symbol = (ueec_ir_symbol){
        .desc = *desc
    };

    if (name) {

        symbol->name = malloc(name_length + 1);

        if (!symbol->name) {
            free(symbol);
            return UEEC_IR_OUT_OF_MEMORY;
        }

        memcpy(
            symbol->name,
            name,
            name_length
        );

        symbol->name[name_length] = '\0';
        symbol->name_length = name_length;
    }

    *result = symbol;

    return UEEC_IR_OK;
}

const ueec_ir_symbol_desc *ueec_ir_symbol_get_desc(
    const ueec_ir_symbol *symbol
)
{
    return symbol ? &symbol->desc : NULL;
}

ueec_ir_name_view ueec_ir_symbol_get_name(
    const ueec_ir_symbol *symbol
)
{
    if (!symbol)
        return (ueec_ir_name_view){0};

    return (ueec_ir_name_view){
        .data = symbol->name,
        .length = symbol->name_length
    };
}

void ueec_ir_symbol_destroy(
    ueec_ir_symbol **symbol
)
{
    if (!symbol || !*symbol)
        return;

    free((*symbol)->name);

    free(*symbol);

    *symbol = NULL;
}

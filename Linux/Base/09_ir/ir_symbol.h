#ifndef UEEC_IR_SYMBOL_H
#define UEEC_IR_SYMBOL_H

#include "ir_status.h"
#include "ir_name.h"

#include <stddef.h>
#include <stdint.h>

#define UEEC_IR_MAX_SYMBOL_NAME 4096u

typedef enum {
    UEEC_IR_SYMBOL_RESERVED = 0,
    UEEC_IR_SYMBOL_UNDEFINED,
    UEEC_IR_SYMBOL_SECTION_RELATIVE,
    UEEC_IR_SYMBOL_ABSOLUTE,
    UEEC_IR_SYMBOL_COMMON
} ueec_ir_symbol_state;

typedef enum {
    UEEC_IR_SYMBOL_BIND_UNKNOWN = 0,
    UEEC_IR_SYMBOL_BIND_LOCAL,
    UEEC_IR_SYMBOL_BIND_GLOBAL,
    UEEC_IR_SYMBOL_BIND_WEAK,
    UEEC_IR_SYMBOL_BIND_UNIQUE
} ueec_ir_symbol_binding;

typedef enum {
    UEEC_IR_SYMBOL_TYPE_UNKNOWN = 0,
    UEEC_IR_SYMBOL_TYPE_NOTYPE,
    UEEC_IR_SYMBOL_TYPE_OBJECT,
    UEEC_IR_SYMBOL_TYPE_FUNC,
    UEEC_IR_SYMBOL_TYPE_SECTION,
    UEEC_IR_SYMBOL_TYPE_FILE,
    UEEC_IR_SYMBOL_TYPE_COMMON,
    UEEC_IR_SYMBOL_TYPE_TLS,
    UEEC_IR_SYMBOL_TYPE_IFUNC
} ueec_ir_symbol_type;

typedef enum {
    UEEC_IR_SYMBOL_VIS_UNKNOWN = 0,
    UEEC_IR_SYMBOL_VIS_DEFAULT,
    UEEC_IR_SYMBOL_VIS_INTERNAL,
    UEEC_IR_SYMBOL_VIS_HIDDEN,
    UEEC_IR_SYMBOL_VIS_PROTECTED
} ueec_ir_symbol_visibility;

typedef struct {

    uint64_t id;

    uint64_t table_section_id;

    uint64_t source_table_index;
    uint64_t source_index;

    ueec_ir_symbol_state state;
    ueec_ir_symbol_binding binding;
    ueec_ir_symbol_type type;
    ueec_ir_symbol_visibility visibility;

    uint64_t section_id;

    uint64_t value;
    uint64_t size;

    uint32_t source_name_offset;
    uint8_t source_info;
    uint8_t source_other;

    uint64_t source_section_index;

} ueec_ir_symbol_desc;

typedef struct ueec_ir_symbol ueec_ir_symbol;

/*
 * Copies the descriptor and symbol name.
 * The output slot must contain NULL.
 * On failure, the output slot is unchanged.
 */
ueec_ir_status ueec_ir_symbol_create(
    const ueec_ir_symbol_desc *desc,
    const char *name,
    size_t name_length,
    ueec_ir_symbol **result
);

const ueec_ir_symbol_desc *ueec_ir_symbol_get_desc(
    const ueec_ir_symbol *symbol
);

ueec_ir_name_view ueec_ir_symbol_get_name(
    const ueec_ir_symbol *symbol
);

void ueec_ir_symbol_destroy(
    ueec_ir_symbol **symbol
);

#endif

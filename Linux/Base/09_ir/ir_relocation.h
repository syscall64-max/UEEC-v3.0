#ifndef UEEC_IR_RELOCATION_H
#define UEEC_IR_RELOCATION_H

#include "ir_source.h"

#include <stdint.h>

typedef enum {
    UEEC_IR_RELOC_ADDEND_IMPLICIT = 0,
    UEEC_IR_RELOC_ADDEND_EXPLICIT
} ueec_ir_relocation_addend_kind;

typedef struct {

    ueec_ir_source_format format;

    uint16_t machine;
    uint8_t object_class;
    uint8_t encoding;

} ueec_ir_relocation_namespace;

typedef struct {

    uint64_t id;

    uint64_t table_section_id;

    uint64_t source_table_index;
    uint64_t source_index;

    uint64_t target_section_id;
    uint64_t source_target_section_index;

    uint64_t symbol_table_section_id;
    uint64_t source_symbol_table_index;

    uint64_t symbol_id;
    uint64_t source_symbol_index;

    uint64_t offset;

    ueec_ir_relocation_namespace source_namespace;

    uint32_t type;

    /*
     * Containing storage field size in bytes.
     * Zero means unknown.
     */
    uint64_t field_size;

    ueec_ir_relocation_addend_kind addend_kind;

    /*
     * Valid only for EXPLICIT addends.
     * IMPLICIT addends remain unresolved.
     */
    int64_t addend;

    uint64_t source_info;

} ueec_ir_relocation_desc;

typedef struct ueec_ir_relocation ueec_ir_relocation;

/*
 * Copies the relocation descriptor.
 * The output slot must contain NULL.
 * On failure, the output slot is unchanged.
 */
ueec_ir_status ueec_ir_relocation_create(
    const ueec_ir_relocation_desc *desc,
    ueec_ir_relocation **result
);

const ueec_ir_relocation_desc *
ueec_ir_relocation_get_desc(
    const ueec_ir_relocation *relocation
);

void ueec_ir_relocation_destroy(
    ueec_ir_relocation **relocation
);

#endif

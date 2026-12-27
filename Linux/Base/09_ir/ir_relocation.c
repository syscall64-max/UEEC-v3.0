#include "ir_relocation.h"

#include <elf.h>
#include <stdlib.h>

struct ueec_ir_relocation {

    ueec_ir_relocation_desc desc;

};

ueec_ir_status ueec_ir_relocation_create(
    const ueec_ir_relocation_desc *desc,
    ueec_ir_relocation **result
)
{
    if (!desc || !result || *result)
        return UEEC_IR_INVALID_ARGUMENT;

    if (desc->id == 0 ||
        desc->table_section_id == 0 ||
        desc->target_section_id == 0 ||
        desc->symbol_table_section_id == 0 ||
        desc->symbol_id == 0)
        return UEEC_IR_INVALID_RELOCATION;

    switch (desc->source_namespace.format) {

    case UEEC_IR_SOURCE_ELF:
        break;

    case UEEC_IR_SOURCE_COFF:
    case UEEC_IR_SOURCE_PE:
        return UEEC_IR_UNSUPPORTED_SOURCE;

    default:
        return UEEC_IR_INVALID_RELOCATION;
    }

    if (desc->source_namespace.object_class !=
            ELFCLASS32 &&
        desc->source_namespace.object_class !=
            ELFCLASS64)
        return UEEC_IR_INVALID_RELOCATION;

    if (desc->source_namespace.encoding !=
            ELFDATA2LSB &&
        desc->source_namespace.encoding !=
            ELFDATA2MSB)
        return UEEC_IR_INVALID_RELOCATION;

    switch (desc->addend_kind) {

    case UEEC_IR_RELOC_ADDEND_IMPLICIT:

        if (desc->addend != 0)
            return UEEC_IR_INVALID_RELOCATION;

        break;

    case UEEC_IR_RELOC_ADDEND_EXPLICIT:
        break;

    default:
        return UEEC_IR_INVALID_RELOCATION;
    }

    if (desc->field_size != 0 &&
        desc->field_size - 1 >
            UINT64_MAX - desc->offset)
        return UEEC_IR_OVERFLOW;

    ueec_ir_relocation *relocation =
        malloc(sizeof(*relocation));

    if (!relocation)
        return UEEC_IR_OUT_OF_MEMORY;

    relocation->desc = *desc;

    *result = relocation;

    return UEEC_IR_OK;
}

const ueec_ir_relocation_desc *
ueec_ir_relocation_get_desc(
    const ueec_ir_relocation *relocation
)
{
    return relocation ? &relocation->desc : NULL;
}

void ueec_ir_relocation_destroy(
    ueec_ir_relocation **relocation
)
{
    if (!relocation || !*relocation)
        return;

    free(*relocation);

    *relocation = NULL;
}

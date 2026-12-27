#include "ir_source.h"

#include <elf.h>

ueec_ir_status ueec_ir_source_validate(
    const ueec_ir_source *source,
    const ueec_ir_target *target
)
{
    if (!source || !target)
        return UEEC_IR_INVALID_ARGUMENT;

    ueec_ir_status status =
        ueec_ir_target_validate(target);

    if (status != UEEC_IR_OK)
        return status;

    switch (source->format) {

    case UEEC_IR_SOURCE_ELF:
        break;

    case UEEC_IR_SOURCE_COFF:
    case UEEC_IR_SOURCE_PE:
        return UEEC_IR_UNSUPPORTED_SOURCE;

    default:
        return UEEC_IR_INVALID_SOURCE;
    }

    const ueec_ir_elf_source *elf =
        &source->elf;

    if (elf->elf_class != ELFCLASS32 &&
        elf->elf_class != ELFCLASS64)
        return UEEC_IR_INVALID_SOURCE;

    if (elf->encoding != ELFDATA2LSB &&
        elf->encoding != ELFDATA2MSB)
        return UEEC_IR_INVALID_SOURCE;

    if (elf->ident_version != EV_CURRENT ||
        elf->header_version != EV_CURRENT)
        return UEEC_IR_INVALID_SOURCE;

    if (elf->object_type != ET_REL)
        return UEEC_IR_UNSUPPORTED_SOURCE;

    ueec_ir_endian source_endian =
        elf->encoding == ELFDATA2LSB
        ? UEEC_IR_ENDIAN_LITTLE
        : UEEC_IR_ENDIAN_BIG;

    if (target->data_endian != UEEC_IR_ENDIAN_UNKNOWN &&
        target->data_endian != source_endian)
        return UEEC_IR_INVALID_TARGET;

    return UEEC_IR_OK;
}

#include "ir_target.h"

#include <stdbool.h>

static bool valid_width(uint16_t width)
{
    return width == 0 ||
           width == 32 ||
           width == 64;
}

ueec_ir_status ueec_ir_target_validate(
    const ueec_ir_target *target
)
{
    if (!target)
        return UEEC_IR_INVALID_ARGUMENT;

    if ((unsigned)target->isa >
        UEEC_IR_ISA_RISCV64)
        return UEEC_IR_INVALID_TARGET;

    if ((unsigned)target->data_endian >
        UEEC_IR_ENDIAN_BIG)
        return UEEC_IR_INVALID_TARGET;

    if ((unsigned)target->instruction_endian >
        UEEC_IR_ENDIAN_BIG)
        return UEEC_IR_INVALID_TARGET;

    if ((unsigned)target->os >
        UEEC_IR_OS_BARE_METAL)
        return UEEC_IR_INVALID_TARGET;

    if ((unsigned)target->abi >
        UEEC_IR_ABI_RISCV_PSABI)
        return UEEC_IR_INVALID_TARGET;

    if ((unsigned)target->calling_convention >
        UEEC_IR_CALL_RISCV)
        return UEEC_IR_INVALID_TARGET;

    if ((unsigned)target->data_model >
        UEEC_IR_MODEL_LLP64)
        return UEEC_IR_INVALID_TARGET;

    if (!valid_width(target->pointer_bits) ||
        !valid_width(target->address_bits))
        return UEEC_IR_INVALID_TARGET;

    if (target->pointer_bits != 0) {

        switch (target->data_model) {

        case UEEC_IR_MODEL_UNKNOWN:
            break;

        case UEEC_IR_MODEL_ILP32:
            if (target->pointer_bits != 32)
                return UEEC_IR_INVALID_TARGET;
            break;

        case UEEC_IR_MODEL_LP64:
        case UEEC_IR_MODEL_LLP64:
            if (target->pointer_bits != 64)
                return UEEC_IR_INVALID_TARGET;
            break;

        default:
            return UEEC_IR_INVALID_TARGET;
        }
    }

    return UEEC_IR_OK;
}

#ifndef UEEC_IR_TARGET_H
#define UEEC_IR_TARGET_H

#include "ir_status.h"

#include <stdint.h>

typedef enum {
    UEEC_IR_ISA_UNKNOWN = 0,
    UEEC_IR_ISA_X86_32,
    UEEC_IR_ISA_X86_64,
    UEEC_IR_ISA_ARM_32,
    UEEC_IR_ISA_AARCH64,
    UEEC_IR_ISA_RISCV32,
    UEEC_IR_ISA_RISCV64
} ueec_ir_isa;

typedef enum {
    UEEC_IR_ENDIAN_UNKNOWN = 0,
    UEEC_IR_ENDIAN_LITTLE,
    UEEC_IR_ENDIAN_BIG
} ueec_ir_endian;

typedef enum {
    UEEC_IR_OS_UNKNOWN = 0,
    UEEC_IR_OS_LINUX,
    UEEC_IR_OS_WINDOWS,
    UEEC_IR_OS_BARE_METAL
} ueec_ir_os;

typedef enum {
    UEEC_IR_ABI_UNKNOWN = 0,
    UEEC_IR_ABI_SYSV,
    UEEC_IR_ABI_AAPCS,
    UEEC_IR_ABI_RISCV_PSABI
} ueec_ir_abi;

typedef enum {
    UEEC_IR_CALL_UNKNOWN = 0,
    UEEC_IR_CALL_SYSV_I386,
    UEEC_IR_CALL_SYSV_AMD64,
    UEEC_IR_CALL_AAPCS32,
    UEEC_IR_CALL_AAPCS64,
    UEEC_IR_CALL_RISCV
} ueec_ir_calling_convention;

typedef enum {
    UEEC_IR_MODEL_UNKNOWN = 0,
    UEEC_IR_MODEL_ILP32,
    UEEC_IR_MODEL_LP64,
    UEEC_IR_MODEL_LLP64
} ueec_ir_data_model;

typedef struct {

    ueec_ir_isa isa;

    ueec_ir_endian data_endian;
    ueec_ir_endian instruction_endian;

    ueec_ir_os os;
    ueec_ir_abi abi;

    ueec_ir_calling_convention calling_convention;

    ueec_ir_data_model data_model;

    uint16_t pointer_bits;
    uint16_t address_bits;

} ueec_ir_target;

ueec_ir_status ueec_ir_target_validate(
    const ueec_ir_target *target
);

#endif

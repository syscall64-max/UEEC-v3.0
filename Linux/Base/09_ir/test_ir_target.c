#include "ir_target.h"

#include <stdbool.h>
#include <stdio.h>

static unsigned passed;
static unsigned failed;

static void check(
    const char *name,
    const ueec_ir_target *target,
    ueec_ir_status expected
)
{
    ueec_ir_status result =
        ueec_ir_target_validate(target);

    bool ok = result == expected;

    printf("%-38s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

int main(void)
{
    const ueec_ir_target unknown = {0};

    const ueec_ir_target profiles[] = {
        {
            .isa = UEEC_IR_ISA_X86_64,
            .data_endian = UEEC_IR_ENDIAN_LITTLE,
            .data_model = UEEC_IR_MODEL_LP64,
            .pointer_bits = 64
        },
        {
            .isa = UEEC_IR_ISA_X86_32,
            .data_endian = UEEC_IR_ENDIAN_LITTLE,
            .data_model = UEEC_IR_MODEL_ILP32,
            .pointer_bits = 32
        },
        {
            .isa = UEEC_IR_ISA_X86_64,
            .data_endian = UEEC_IR_ENDIAN_LITTLE,
            .data_model = UEEC_IR_MODEL_ILP32,
            .pointer_bits = 32
        },
        {
            .isa = UEEC_IR_ISA_AARCH64,
            .data_endian = UEEC_IR_ENDIAN_LITTLE,
            .data_model = UEEC_IR_MODEL_LP64,
            .pointer_bits = 64
        },
        {
            .isa = UEEC_IR_ISA_AARCH64,
            .data_endian = UEEC_IR_ENDIAN_BIG,
            .data_model = UEEC_IR_MODEL_LP64,
            .pointer_bits = 64
        },
        {
            .isa = UEEC_IR_ISA_ARM_32,
            .data_endian = UEEC_IR_ENDIAN_LITTLE,
            .data_model = UEEC_IR_MODEL_ILP32,
            .pointer_bits = 32
        },
        {
            .isa = UEEC_IR_ISA_RISCV64,
            .data_endian = UEEC_IR_ENDIAN_LITTLE,
            .data_model = UEEC_IR_MODEL_LP64,
            .pointer_bits = 64
        },
        {
            .isa = UEEC_IR_ISA_RISCV32,
            .data_endian = UEEC_IR_ENDIAN_LITTLE,
            .data_model = UEEC_IR_MODEL_ILP32,
            .pointer_bits = 32
        }
    };

    const char *names[] = {
        "x86-64 LP64",
        "i386 ILP32",
        "x32 ILP32",
        "AArch64 LE",
        "AArch64 BE",
        "ARMv7",
        "RISC-V 64",
        "RISC-V 32"
    };

    check("Unknown target",
          &unknown, UEEC_IR_OK);

    for (size_t i = 0;
         i < sizeof(profiles) / sizeof(profiles[0]);
         ++i) {

        check(names[i], &profiles[i], UEEC_IR_OK);
    }

    ueec_ir_target target = profiles[0];

    target.pointer_bits = 0;

    check("Unknown pointer width",
          &target, UEEC_IR_OK);

    target = profiles[0];

    target.data_model = UEEC_IR_MODEL_LLP64;
    target.os = UEEC_IR_OS_WINDOWS;

    check("LLP64 representation",
          &target, UEEC_IR_OK);

    /* Invalid enumeration values. */

    target = profiles[0];

    target.isa = (ueec_ir_isa)999;

    check("Invalid ISA",
          &target, UEEC_IR_INVALID_TARGET);

    target = profiles[0];

    target.data_endian = (ueec_ir_endian)999;

    check("Invalid data byte order",
          &target, UEEC_IR_INVALID_TARGET);

    target = profiles[0];

    target.instruction_endian = (ueec_ir_endian)999;

    check("Invalid instruction byte order",
          &target, UEEC_IR_INVALID_TARGET);

    target = profiles[0];

    target.os = (ueec_ir_os)999;

    check("Invalid OS",
          &target, UEEC_IR_INVALID_TARGET);

    target = profiles[0];

    target.abi = (ueec_ir_abi)999;

    check("Invalid ABI",
          &target, UEEC_IR_INVALID_TARGET);

    target = profiles[0];

    target.calling_convention =
        (ueec_ir_calling_convention)999;

    check("Invalid calling convention",
          &target, UEEC_IR_INVALID_TARGET);

    target = profiles[0];

    target.data_model = (ueec_ir_data_model)999;

    check("Invalid data model",
          &target, UEEC_IR_INVALID_TARGET);

    /* Width validation. */

    target = profiles[0];

    target.pointer_bits = 17;

    check("Invalid pointer width",
          &target, UEEC_IR_INVALID_TARGET);

    target = profiles[0];

    target.address_bits = 65;

    check("Invalid address width",
          &target, UEEC_IR_INVALID_TARGET);

    /* Data model consistency. */

    target = profiles[0];

    target.data_model = UEEC_IR_MODEL_ILP32;

    check("ILP32 with 64-bit pointer",
          &target, UEEC_IR_INVALID_TARGET);

    target = profiles[1];

    target.data_model = UEEC_IR_MODEL_LP64;

    check("LP64 with 32-bit pointer",
          &target, UEEC_IR_INVALID_TARGET);

    target = profiles[1];

    target.data_model = UEEC_IR_MODEL_LLP64;

    check("LLP64 with 32-bit pointer",
          &target, UEEC_IR_INVALID_TARGET);

    check("NULL target",
          NULL, UEEC_IR_INVALID_ARGUMENT);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

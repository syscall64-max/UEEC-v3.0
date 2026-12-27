#ifndef UEEC_IR_ELF_VALIDATE_H
#define UEEC_IR_ELF_VALIDATE_H

#include "ir_validate.h"

/*
 * Shared ELF-to-IR section classification.
 */
ueec_ir_section_kind ueec_ir_elf_section_kind(
    uint32_t source_type,
    uint64_t source_flags
);

uint32_t ueec_ir_elf_section_attributes(
    uint32_t source_type,
    uint64_t source_flags
);

/*
 * Validates ELF source metadata and its consistency
 * with the module's normalized sections.
 */
ueec_ir_status ueec_ir_validate_elf_sections(
    const ueec_ir_module *module,
    ueec_ir_validation_result *result
);


ueec_ir_symbol_state ueec_ir_elf_symbol_state(
    uint64_t source_section_index
);

ueec_ir_symbol_binding ueec_ir_elf_symbol_binding(
    uint8_t source_info
);

ueec_ir_symbol_type ueec_ir_elf_symbol_type(
    uint8_t source_info
);

ueec_ir_symbol_visibility ueec_ir_elf_symbol_visibility(
    uint8_t source_other
);

ueec_ir_status ueec_ir_validate_elf_symbols(
    const ueec_ir_module *module,
    ueec_ir_validation_result *result
);

/*
 * Validates the complete ELF-derived IR module.
 *
 * Does not apply relocations or establish
 * architecture-specific runtime compatibility.
 */
ueec_ir_status ueec_ir_validate_elf_module(
    const ueec_ir_module *module,
    ueec_ir_validation_result *result
);

/*
 * Validates the complete ELF-derived IR module.
 *
 * Does not apply relocations or establish
 * architecture-specific runtime compatibility.
 */
ueec_ir_status ueec_ir_validate_elf_module(
    const ueec_ir_module *module,
    ueec_ir_validation_result *result
);

#endif

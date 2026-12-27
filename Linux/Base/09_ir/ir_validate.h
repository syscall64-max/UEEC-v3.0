#ifndef UEEC_IR_VALIDATE_H
#define UEEC_IR_VALIDATE_H

#include "ir_module.h"

typedef enum {
    UEEC_IR_VALIDATION_NONE = 0,
    UEEC_IR_VALIDATION_MODULE,
    UEEC_IR_VALIDATION_SECTION,
    UEEC_IR_VALIDATION_SYMBOL,
    UEEC_IR_VALIDATION_RELOCATION
} ueec_ir_validation_entity;

typedef struct {

    ueec_ir_status status;

    ueec_ir_validation_entity entity;

    size_t index;

    uint64_t id;

} ueec_ir_validation_result;

/*
 * Validates module metadata, sections and payloads.
 *
 * Does not validate symbols or relocations.
 *
 * The diagnostic result is optional.
 * SIZE_MAX indicates no collection index.
 *
 * The module is not modified.
 */
ueec_ir_status ueec_ir_validate_module_sections(
    const ueec_ir_module *module,
    ueec_ir_validation_result *result
);

/*
 * Validates complete module structure and
 * all section, symbol and relocation references.
 *
 * Does not validate architecture-specific
 * relocation semantics or runtime compatibility.
 */
ueec_ir_status ueec_ir_validate_module(
    const ueec_ir_module *module,
    ueec_ir_validation_result *result
);

#endif

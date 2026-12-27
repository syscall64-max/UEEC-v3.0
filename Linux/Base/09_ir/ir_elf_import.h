#ifndef UEEC_IR_ELF_IMPORT_H
#define UEEC_IR_ELF_IMPORT_H

#include "ir_elf_validate.h"
#include "elf_ident.h"

#define UEEC_IR_MAX_ELF_INPUT_SIZE \
    (64u * 1024u * 1024u)

typedef enum {
    UEEC_IR_IMPORT_NONE = 0,
    UEEC_IR_IMPORT_INPUT,
    UEEC_IR_IMPORT_HEADER,
    UEEC_IR_IMPORT_SECTION_TABLE,
    UEEC_IR_IMPORT_MODULE,
    UEEC_IR_IMPORT_SECTION,
    UEEC_IR_IMPORT_SYMBOL,
    UEEC_IR_IMPORT_RELOCATION,
    UEEC_IR_IMPORT_VALIDATION
} ueec_ir_import_phase;

typedef struct {

    ueec_ir_status status;

    ueec_elf_status elf_status;

    ueec_ir_import_phase phase;

    uint64_t source_section_index;
    uint64_t source_record_index;

    ueec_ir_validation_result validation;

} ueec_ir_import_result;

/*
 * Imports ELF ET_REL module metadata and sections.
 *
 * Symbols and relocations are not imported.
 *
 * The resulting module owns its imported data.
 * The input buffer may be released after success.
 *
 * The output slot must contain NULL.
 * On failure, the output slot is unchanged.
 *
 * The diagnostic result is optional.
 */
ueec_ir_status ueec_ir_import_elf_sections(
    const uint8_t *data,
    size_t size,
    const char *source_name,
    size_t source_name_length,
    ueec_ir_module **result,
    ueec_ir_import_result *diagnostic
);

/*
 * Imports ELF ET_REL module metadata, sections
 * and symbols.
 *
 * Relocations are not imported.
 *
 * The resulting module owns its imported data.
 */
ueec_ir_status ueec_ir_import_elf_symbols(
    const uint8_t *data,
    size_t size,
    const char *source_name,
    size_t source_name_length,
    ueec_ir_module **result,
    ueec_ir_import_result *diagnostic
);

/*
 * Imports a complete ELF ET_REL module.
 *
 * Sections, symbols and REL/RELA records are imported.
 * Relocations are not applied.
 *
 * Implicit addends and relocation field sizes remain
 * unresolved.
 *
 * The resulting module owns its imported data.
 */
ueec_ir_status ueec_ir_import_elf_module(
    const uint8_t *data,
    size_t size,
    const char *source_name,
    size_t source_name_length,
    ueec_ir_module **result,
    ueec_ir_import_result *diagnostic
);

#endif

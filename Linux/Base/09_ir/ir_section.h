#ifndef UEEC_IR_SECTION_H
#define UEEC_IR_SECTION_H

#include "ir_name.h"
#include "ir_payload.h"

#include <stdint.h>

#define UEEC_IR_MAX_SECTION_NAME 4096u

typedef enum {
    UEEC_IR_SECTION_OTHER = 0,
    UEEC_IR_SECTION_INACTIVE,
    UEEC_IR_SECTION_CODE,
    UEEC_IR_SECTION_RODATA,
    UEEC_IR_SECTION_DATA,
    UEEC_IR_SECTION_BSS,
    UEEC_IR_SECTION_METADATA
} ueec_ir_section_kind;

enum {
    UEEC_IR_SECTION_ALLOC = 1u << 0,
    UEEC_IR_SECTION_WRITE = 1u << 1,
    UEEC_IR_SECTION_EXEC  = 1u << 2,
    UEEC_IR_SECTION_TLS   = 1u << 3
};

typedef struct {

    uint64_t id;
    uint64_t source_index;

    ueec_ir_section_kind kind;

    uint32_t attributes;

    uint64_t alignment;

    uint32_t source_name_offset;
    uint32_t source_type;

    uint64_t source_flags;
    uint64_t source_address;
    uint64_t source_file_offset;
    uint64_t source_size;

    uint32_t source_link;
    uint32_t source_info;

    uint64_t source_entry_size;

} ueec_ir_section_desc;

typedef struct ueec_ir_section ueec_ir_section;

/*
 * Transfers payload ownership on success.
 * On failure, both output and payload are unchanged.
 * The result slot must contain NULL.
 */
ueec_ir_status ueec_ir_section_create(
    const ueec_ir_section_desc *desc,
    const char *name,
    size_t name_length,
    ueec_ir_payload **payload,
    ueec_ir_section **result
);

const ueec_ir_section_desc *ueec_ir_section_get_desc(
    const ueec_ir_section *section
);

ueec_ir_name_view ueec_ir_section_get_name(
    const ueec_ir_section *section
);

const ueec_ir_payload *ueec_ir_section_get_payload(
    const ueec_ir_section *section
);

void ueec_ir_section_destroy(
    ueec_ir_section **section
);

#endif

#ifndef UEEC_IR_SOURCE_H
#define UEEC_IR_SOURCE_H

#include "ir_target.h"

#include <stdint.h>

typedef enum {
    UEEC_IR_SOURCE_UNKNOWN = 0,
    UEEC_IR_SOURCE_ELF,
    UEEC_IR_SOURCE_COFF,
    UEEC_IR_SOURCE_PE
} ueec_ir_source_format;

typedef struct {

    uint8_t elf_class;
    uint8_t encoding;
    uint8_t ident_version;
    uint8_t osabi;
    uint8_t abi_version;

    uint16_t object_type;
    uint16_t machine;

    uint32_t header_version;
    uint32_t flags;

    uint64_t entry;

    uint64_t section_table_offset;
    uint64_t section_count;
    uint64_t section_name_table_index;

    uint16_t section_entry_size;

} ueec_ir_elf_source;

typedef struct {

    ueec_ir_source_format format;

    uint64_t file_size;

    ueec_ir_elf_source elf;

} ueec_ir_source;

ueec_ir_status ueec_ir_source_validate(
    const ueec_ir_source *source,
    const ueec_ir_target *target
);

#endif

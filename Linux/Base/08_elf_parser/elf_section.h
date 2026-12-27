#ifndef UEEC_ELF_SECTION_H
#define UEEC_ELF_SECTION_H

#include "elf_header.h"

typedef struct {
    uint64_t offset;
    uint64_t count;
    uint16_t entry_size;
    uint64_t name_table_index;
} ueec_elf_section_table;

typedef struct {
    uint32_t name;
    uint32_t type;

    uint64_t flags;
    uint64_t address;
    uint64_t offset;
    uint64_t size;

    uint32_t link;
    uint32_t info;

    uint64_t alignment;
    uint64_t entry_size;

} ueec_elf_section;

ueec_elf_status ueec_elf_get_section_table(
    const uint8_t *data,
    size_t size,
    ueec_elf_section_table *result
);

ueec_elf_status ueec_elf_parse_section(
    const uint8_t *data,
    size_t size,
    uint64_t index,
    ueec_elf_section *result
);

#endif

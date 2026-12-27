#ifndef UEEC_ELF_RELOCATION_H
#define UEEC_ELF_RELOCATION_H

#include "elf_symbol.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint64_t section_index;
    uint64_t symbol_table_index;
    uint64_t target_section_index;
    uint64_t count;
    uint64_t entry_size;
    bool has_addend;
} ueec_elf_relocation_table;

typedef struct {
    uint64_t offset;
    uint64_t info;
    uint32_t symbol_index;
    uint32_t type;
    bool has_addend;
    int64_t addend;
} ueec_elf_relocation;

ueec_elf_status ueec_elf_get_relocation_table(
    const uint8_t *data,
    size_t size,
    uint64_t table_index,
    ueec_elf_relocation_table *result
);

ueec_elf_status ueec_elf_parse_relocation(
    const uint8_t *data,
    size_t size,
    uint64_t table_index,
    uint64_t relocation_index,
    ueec_elf_relocation *result
);

#endif

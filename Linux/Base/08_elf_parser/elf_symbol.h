#ifndef UEEC_ELF_SYMBOL_H
#define UEEC_ELF_SYMBOL_H

#include "elf_string.h"
#include "elf_payload.h"

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint64_t section_index;
    uint64_t string_table_index;
    uint64_t count;
    uint64_t entry_size;
    uint64_t first_nonlocal;
} ueec_elf_symbol_table;

typedef struct {
    uint32_t name;
    uint8_t info;
    uint8_t other;
    uint16_t section_index;
    uint64_t value;
    uint64_t size;
} ueec_elf_symbol;

ueec_elf_status ueec_elf_get_symbol_table(
    const uint8_t *data,
    size_t size,
    uint64_t table_index,
    ueec_elf_symbol_table *result
);

ueec_elf_status ueec_elf_parse_symbol(
    const uint8_t *data,
    size_t size,
    uint64_t table_index,
    uint64_t symbol_index,
    ueec_elf_symbol *result
);

ueec_elf_status ueec_elf_get_symbol_name(
    const uint8_t *data,
    size_t size,
    uint64_t table_index,
    uint64_t symbol_index,
    ueec_elf_string_view *result
);

#endif

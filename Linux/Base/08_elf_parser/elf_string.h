#ifndef UEEC_ELF_STRING_H
#define UEEC_ELF_STRING_H

#include "elf_section.h"

#include <stddef.h>
#include <stdint.h>

typedef struct {
    const char *data;
    size_t length;
} ueec_elf_string_view;

ueec_elf_status ueec_elf_get_string(
    const uint8_t *data,
    size_t size,
    uint64_t table_index,
    uint64_t string_offset,
    ueec_elf_string_view *result
);

ueec_elf_status ueec_elf_get_section_name(
    const uint8_t *data,
    size_t size,
    uint64_t section_index,
    ueec_elf_string_view *result
);

#endif

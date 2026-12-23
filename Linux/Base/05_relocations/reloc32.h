#ifndef UEEC_RELOC32_H
#define UEEC_RELOC32_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    UEEC_R_X86_64_PC32 = 2,
    UEEC_R_X86_64_PLT32 = 4,
    UEEC_R_X86_64_32 = 10
};

bool ueec_relocate32(
    uint8_t *code,
    size_t code_size,
    size_t offset,
    uint32_t type,
    uint64_t section_address,
    uint64_t symbol_address,
    int64_t addend
);

#endif

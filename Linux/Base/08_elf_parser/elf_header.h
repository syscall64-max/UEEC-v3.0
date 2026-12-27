#ifndef UEEC_ELF_HEADER_H
#define UEEC_ELF_HEADER_H

#include "elf_ident.h"

typedef struct {
    ueec_elf_ident ident;

    uint16_t type;
    uint16_t machine;
    uint32_t version;

    uint64_t entry;
    uint64_t phoff;
    uint64_t shoff;

    uint32_t flags;

    uint16_t ehsize;
    uint16_t phentsize;
    uint16_t phnum;
    uint16_t shentsize;
    uint16_t shnum;
    uint16_t shstrndx;

} ueec_elf_header;

ueec_elf_status ueec_elf_parse_header(
    const uint8_t *data,
    size_t size,
    ueec_elf_header *result
);

#endif

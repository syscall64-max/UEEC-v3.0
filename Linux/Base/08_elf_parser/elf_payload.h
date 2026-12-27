#ifndef UEEC_ELF_PAYLOAD_H
#define UEEC_ELF_PAYLOAD_H

#include "elf_section.h"

#include <stddef.h>
#include <stdint.h>

typedef enum {
    UEEC_ELF_PAYLOAD_NONE = 0,
    UEEC_ELF_PAYLOAD_FILE,
    UEEC_ELF_PAYLOAD_ZERO_FILL
} ueec_elf_payload_kind;

typedef struct {
    ueec_elf_payload_kind kind;
    const uint8_t *data;
    size_t file_size;
    uint64_t logical_size;
} ueec_elf_payload;

ueec_elf_status ueec_elf_get_section_payload(
    const uint8_t *data,
    size_t size,
    uint64_t section_index,
    ueec_elf_payload *result
);

const char *ueec_elf_payload_kind_string(
    ueec_elf_payload_kind kind
);

#endif

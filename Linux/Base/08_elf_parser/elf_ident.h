#ifndef UEEC_ELF_IDENT_H
#define UEEC_ELF_IDENT_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    UEEC_ELF_OK = 0,
    UEEC_ELF_INVALID_ARGUMENT,
    UEEC_ELF_TRUNCATED,
    UEEC_ELF_INVALID_MAGIC,
    UEEC_ELF_INVALID_CLASS,
    UEEC_ELF_INVALID_ENCODING,
    UEEC_ELF_INVALID_VERSION,
    UEEC_ELF_INVALID_HEADER_SIZE,
    UEEC_ELF_INVALID_SECTION_TABLE,
    UEEC_ELF_INVALID_SECTION_INDEX,
    UEEC_ELF_UNSUPPORTED_EXTENDED_INDEX,
    UEEC_ELF_INVALID_STRING_TABLE,
    UEEC_ELF_INVALID_STRING_OFFSET,
    UEEC_ELF_NO_SECTION_NAMES,
    UEEC_ELF_UNSUPPORTED_COMPRESSED_SECTION,
    UEEC_ELF_INVALID_SECTION_PAYLOAD,
    UEEC_ELF_INVALID_SYMBOL_TABLE,
    UEEC_ELF_INVALID_SYMBOL_INDEX,
    UEEC_ELF_INVALID_SYMBOL_SECTION,
    UEEC_ELF_INVALID_RELOCATION_TABLE,
    UEEC_ELF_INVALID_RELOCATION_INDEX,
    UEEC_ELF_INVALID_RELOCATION_SYMBOL,
    UEEC_ELF_INVALID_RELOCATION_TARGET
} ueec_elf_status;

typedef struct {
    uint8_t elf_class;
    uint8_t encoding;
    uint8_t version;
    uint8_t osabi;
    uint8_t abi_version;
} ueec_elf_ident;

ueec_elf_status ueec_elf_parse_ident(
    const uint8_t *data,
    size_t size,
    ueec_elf_ident *result
);

const char *ueec_elf_status_string(
    ueec_elf_status status
);

#endif

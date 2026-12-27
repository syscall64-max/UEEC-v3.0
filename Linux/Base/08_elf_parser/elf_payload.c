#include "elf_payload.h"

#include <elf.h>

ueec_elf_status ueec_elf_get_section_payload(
    const uint8_t *data,
    size_t size,
    uint64_t section_index,
    ueec_elf_payload *result
)
{
    if (!data || !result)
        return UEEC_ELF_INVALID_ARGUMENT;

    ueec_elf_section section;

    ueec_elf_status status =
        ueec_elf_parse_section(
            data,
            size,
            section_index,
            &section
        );

    if (status != UEEC_ELF_OK)
        return status;

    ueec_elf_payload payload = {0};

    if (section.type == SHT_NULL) {
        payload.kind = UEEC_ELF_PAYLOAD_NONE;

        *result = payload;
        return UEEC_ELF_OK;
    }

    if (section.flags & SHF_COMPRESSED)
        return UEEC_ELF_UNSUPPORTED_COMPRESSED_SECTION;

    if (section.type == SHT_NOBITS) {
        payload.kind = UEEC_ELF_PAYLOAD_ZERO_FILL;
        payload.logical_size = section.size;

        *result = payload;
        return UEEC_ELF_OK;
    }

    if (section.offset > size ||
        section.size > size - (size_t)section.offset)
        return UEEC_ELF_INVALID_SECTION_PAYLOAD;

    payload.kind = UEEC_ELF_PAYLOAD_FILE;
    payload.logical_size = section.size;
    payload.file_size = (size_t)section.size;

    if (payload.file_size != 0)
        payload.data = data + (size_t)section.offset;

    *result = payload;

    return UEEC_ELF_OK;
}

const char *ueec_elf_payload_kind_string(
    ueec_elf_payload_kind kind
)
{
    switch (kind) {
    case UEEC_ELF_PAYLOAD_NONE:
        return "NONE";

    case UEEC_ELF_PAYLOAD_FILE:
        return "FILE";

    case UEEC_ELF_PAYLOAD_ZERO_FILL:
        return "ZERO_FILL";

    default:
        return "UNKNOWN";
    }
}

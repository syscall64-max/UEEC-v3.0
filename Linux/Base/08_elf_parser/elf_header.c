#include "elf_header.h"
#include "elf_bytes.h"

#include <elf.h>
#include <stdbool.h>

ueec_elf_status ueec_elf_parse_header(
    const uint8_t *data,
    size_t size,
    ueec_elf_header *result
)
{
    if (!data || !result)
        return UEEC_ELF_INVALID_ARGUMENT;

    ueec_elf_header header = {0};

    ueec_elf_status status =
        ueec_elf_parse_ident(
            data,
            size,
            &header.ident
        );

    if (status != UEEC_ELF_OK)
        return status;

    bool elf64 =
        header.ident.elf_class == ELFCLASS64;

    bool le =
        header.ident.encoding == ELFDATA2LSB;

    size_t required_size = elf64 ? 64 : 52;

    if (size < required_size)
        return UEEC_ELF_TRUNCATED;

    header.type =
        (uint16_t)ueec_elf_read_uint(data + 16, 2, le);

    header.machine =
        (uint16_t)ueec_elf_read_uint(data + 18, 2, le);

    header.version =
        (uint32_t)ueec_elf_read_uint(data + 20, 4, le);

    if (header.version != EV_CURRENT)
        return UEEC_ELF_INVALID_VERSION;

    if (elf64) {
        header.entry =
            ueec_elf_read_uint(data + 24, 8, le);

        header.phoff =
            ueec_elf_read_uint(data + 32, 8, le);

        header.shoff =
            ueec_elf_read_uint(data + 40, 8, le);

        header.flags =
            (uint32_t)ueec_elf_read_uint(data + 48, 4, le);

        header.ehsize =
            (uint16_t)ueec_elf_read_uint(data + 52, 2, le);

        header.phentsize =
            (uint16_t)ueec_elf_read_uint(data + 54, 2, le);

        header.phnum =
            (uint16_t)ueec_elf_read_uint(data + 56, 2, le);

        header.shentsize =
            (uint16_t)ueec_elf_read_uint(data + 58, 2, le);

        header.shnum =
            (uint16_t)ueec_elf_read_uint(data + 60, 2, le);

        header.shstrndx =
            (uint16_t)ueec_elf_read_uint(data + 62, 2, le);

    } else {
        header.entry =
            ueec_elf_read_uint(data + 24, 4, le);

        header.phoff =
            ueec_elf_read_uint(data + 28, 4, le);

        header.shoff =
            ueec_elf_read_uint(data + 32, 4, le);

        header.flags =
            (uint32_t)ueec_elf_read_uint(data + 36, 4, le);

        header.ehsize =
            (uint16_t)ueec_elf_read_uint(data + 40, 2, le);

        header.phentsize =
            (uint16_t)ueec_elf_read_uint(data + 42, 2, le);

        header.phnum =
            (uint16_t)ueec_elf_read_uint(data + 44, 2, le);

        header.shentsize =
            (uint16_t)ueec_elf_read_uint(data + 46, 2, le);

        header.shnum =
            (uint16_t)ueec_elf_read_uint(data + 48, 2, le);

        header.shstrndx =
            (uint16_t)ueec_elf_read_uint(data + 50, 2, le);
    }

    if (header.ehsize != required_size)
        return UEEC_ELF_INVALID_HEADER_SIZE;

    *result = header;

    return UEEC_ELF_OK;
}

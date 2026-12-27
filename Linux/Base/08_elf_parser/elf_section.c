#include "elf_section.h"
#include "elf_bytes.h"

#include <elf.h>

static ueec_elf_status parse_table(
    const uint8_t *data,
    size_t size,
    ueec_elf_header *header,
    ueec_elf_section_table *table
)
{
    ueec_elf_status status =
        ueec_elf_parse_header(data, size, header);

    if (status != UEEC_ELF_OK)
        return status;

    if (header->shoff == 0) {
        if (header->shnum != 0 ||
            header->shstrndx != SHN_UNDEF)
            return UEEC_ELF_INVALID_SECTION_TABLE;

        *table = (ueec_elf_section_table){0};

        return UEEC_ELF_OK;
    }

    if (header->shnum == 0 ||
        header->shstrndx == SHN_XINDEX)
        return UEEC_ELF_UNSUPPORTED_EXTENDED_INDEX;

    if (header->shnum >= SHN_LORESERVE)
        return UEEC_ELF_INVALID_SECTION_TABLE;

    uint16_t expected_size =
        header->ident.elf_class == ELFCLASS64
            ? 64 : 40;

    if (header->shentsize != expected_size)
        return UEEC_ELF_INVALID_SECTION_TABLE;

    if (header->shoff < header->ehsize ||
        header->shoff > size)
        return UEEC_ELF_INVALID_SECTION_TABLE;

    size_t available =
        size - (size_t)header->shoff;

    /*
     * Validate the complete table without
     * overflowing multiplication.
     */
    if (header->shnum > available / expected_size)
        return UEEC_ELF_INVALID_SECTION_TABLE;

    if (header->shstrndx != SHN_UNDEF &&
        header->shstrndx >= header->shnum)
        return UEEC_ELF_INVALID_SECTION_TABLE;

    *table = (ueec_elf_section_table){
        .offset = header->shoff,
        .count = header->shnum,
        .entry_size = expected_size,
        .name_table_index = header->shstrndx
    };

    return UEEC_ELF_OK;
}

ueec_elf_status ueec_elf_get_section_table(
    const uint8_t *data,
    size_t size,
    ueec_elf_section_table *result
)
{
    if (!data || !result)
        return UEEC_ELF_INVALID_ARGUMENT;

    ueec_elf_header header;
    ueec_elf_section_table table;

    ueec_elf_status status =
        parse_table(data, size, &header, &table);

    if (status != UEEC_ELF_OK)
        return status;

    *result = table;

    return UEEC_ELF_OK;
}

ueec_elf_status ueec_elf_parse_section(
    const uint8_t *data,
    size_t size,
    uint64_t index,
    ueec_elf_section *result
)
{
    if (!data || !result)
        return UEEC_ELF_INVALID_ARGUMENT;

    ueec_elf_header header;
    ueec_elf_section_table table;

    ueec_elf_status status =
        parse_table(data, size, &header, &table);

    if (status != UEEC_ELF_OK)
        return status;

    if (index >= table.count)
        return UEEC_ELF_INVALID_SECTION_INDEX;

    size_t offset =
        (size_t)table.offset +
        (size_t)index * table.entry_size;

    const uint8_t *p = data + offset;

    bool elf64 =
        header.ident.elf_class == ELFCLASS64;

    bool le =
        header.ident.encoding == ELFDATA2LSB;

    ueec_elf_section section = {0};

    section.name =
        (uint32_t)ueec_elf_read_uint(p, 4, le);

    section.type =
        (uint32_t)ueec_elf_read_uint(p + 4, 4, le);

    if (elf64) {
        section.flags =
            ueec_elf_read_uint(p + 8, 8, le);

        section.address =
            ueec_elf_read_uint(p + 16, 8, le);

        section.offset =
            ueec_elf_read_uint(p + 24, 8, le);

        section.size =
            ueec_elf_read_uint(p + 32, 8, le);

        section.link =
            (uint32_t)ueec_elf_read_uint(p + 40, 4, le);

        section.info =
            (uint32_t)ueec_elf_read_uint(p + 44, 4, le);

        section.alignment =
            ueec_elf_read_uint(p + 48, 8, le);

        section.entry_size =
            ueec_elf_read_uint(p + 56, 8, le);

    } else {
        section.flags =
            ueec_elf_read_uint(p + 8, 4, le);

        section.address =
            ueec_elf_read_uint(p + 12, 4, le);

        section.offset =
            ueec_elf_read_uint(p + 16, 4, le);

        section.size =
            ueec_elf_read_uint(p + 20, 4, le);

        section.link =
            (uint32_t)ueec_elf_read_uint(p + 24, 4, le);

        section.info =
            (uint32_t)ueec_elf_read_uint(p + 28, 4, le);

        section.alignment =
            ueec_elf_read_uint(p + 32, 4, le);

        section.entry_size =
            ueec_elf_read_uint(p + 36, 4, le);
    }

    *result = section;

    return UEEC_ELF_OK;
}

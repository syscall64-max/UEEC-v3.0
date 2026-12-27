#include "elf_string.h"

#include <elf.h>

ueec_elf_status ueec_elf_get_string(
    const uint8_t *data,
    size_t size,
    uint64_t table_index,
    uint64_t string_offset,
    ueec_elf_string_view *result
)
{
    if (!data || !result)
        return UEEC_ELF_INVALID_ARGUMENT;

    ueec_elf_section table;

    ueec_elf_status status =
        ueec_elf_parse_section(
            data,
            size,
            table_index,
            &table
        );

    if (status != UEEC_ELF_OK)
        return status;

    if (table.type != SHT_STRTAB)
        return UEEC_ELF_INVALID_STRING_TABLE;

    if (table.flags & SHF_COMPRESSED)
        return UEEC_ELF_UNSUPPORTED_COMPRESSED_SECTION;

    if (table.offset > size ||
        table.size > size - (size_t)table.offset)
        return UEEC_ELF_INVALID_STRING_TABLE;

    if (table.size == 0)
        return UEEC_ELF_INVALID_STRING_OFFSET;

    const uint8_t *strings =
        data + (size_t)table.offset;

    const size_t table_size = (size_t)table.size;

    if (strings[0] != 0 ||
        strings[table_size - 1] != 0)
        return UEEC_ELF_INVALID_STRING_TABLE;

    if (string_offset >= table.size)
        return UEEC_ELF_INVALID_STRING_OFFSET;

    const size_t start = (size_t)string_offset;

    size_t end = start;

    while (end < table_size && strings[end] != 0)
        ++end;

    if (end == table_size)
        return UEEC_ELF_INVALID_STRING_TABLE;

    const ueec_elf_string_view view = {
        .data = (const char *)(strings + start),
        .length = end - start
    };

    *result = view;

    return UEEC_ELF_OK;
}

ueec_elf_status ueec_elf_get_section_name(
    const uint8_t *data,
    size_t size,
    uint64_t section_index,
    ueec_elf_string_view *result
)
{
    if (!data || !result)
        return UEEC_ELF_INVALID_ARGUMENT;

    ueec_elf_section_table table;

    ueec_elf_status status =
        ueec_elf_get_section_table(
            data, size, &table
        );

    if (status != UEEC_ELF_OK)
        return status;

    ueec_elf_section section;

    status = ueec_elf_parse_section(
        data,
        size,
        section_index,
        &section
    );

    if (status != UEEC_ELF_OK)
        return status;

    if (table.name_table_index == SHN_UNDEF)
        return UEEC_ELF_NO_SECTION_NAMES;

    return ueec_elf_get_string(
        data,
        size,
        table.name_table_index,
        section.name,
        result
    );
}

#include "elf_symbol.h"
#include "elf_header.h"
#include "elf_bytes.h"

#include <elf.h>
#include <stdbool.h>

typedef struct {
    ueec_elf_symbol_table table;
    ueec_elf_payload payload;
    uint64_t section_count;
    bool elf64;
    bool little;
} symbol_context;

static ueec_elf_status parse_table(
    const uint8_t *data,
    size_t size,
    uint64_t table_index,
    symbol_context *result
)
{
    ueec_elf_header header;
    ueec_elf_section_table sections;
    ueec_elf_section section;

    ueec_elf_status status =
        ueec_elf_parse_header(data, size, &header);

    if (status != UEEC_ELF_OK)
        return status;

    status = ueec_elf_get_section_table(
        data, size, &sections
    );

    if (status != UEEC_ELF_OK)
        return status;

    status = ueec_elf_parse_section(
        data, size, table_index, &section
    );

    if (status != UEEC_ELF_OK)
        return status;

    if (section.type != SHT_SYMTAB &&
        section.type != SHT_DYNSYM)
        return UEEC_ELF_INVALID_SYMBOL_TABLE;

    bool elf64 =
        header.ident.elf_class == ELFCLASS64;

    bool little =
        header.ident.encoding == ELFDATA2LSB;

    const uint64_t expected_size =
        elf64 ? 24 : 16;

    if (section.entry_size != expected_size ||
        section.size == 0 ||
        section.size % expected_size != 0)
        return UEEC_ELF_INVALID_SYMBOL_TABLE;

    uint64_t count =
        section.size / expected_size;

    if (section.info == 0 ||
        section.info > count)
        return UEEC_ELF_INVALID_SYMBOL_TABLE;

    if (section.link == SHN_UNDEF ||
        section.link >= sections.count)
        return UEEC_ELF_INVALID_SYMBOL_TABLE;

    ueec_elf_payload payload;

    status = ueec_elf_get_section_payload(
        data, size, table_index, &payload
    );

    if (status != UEEC_ELF_OK)
        return status;

    if (payload.kind != UEEC_ELF_PAYLOAD_FILE ||
        !payload.data)
        return UEEC_ELF_INVALID_SYMBOL_TABLE;

    /* Validate the linked string table. */

    ueec_elf_string_view empty;

    status = ueec_elf_get_string(
        data,
        size,
        section.link,
        0,
        &empty
    );

    if (status != UEEC_ELF_OK)
        return status;

    const symbol_context context = {
        .table = {
            .section_index = table_index,
            .string_table_index = section.link,
            .count = count,
            .entry_size = expected_size,
            .first_nonlocal = section.info
        },
        .payload = payload,
        .section_count = sections.count,
        .elf64 = elf64,
        .little = little
    };

    *result = context;

    return UEEC_ELF_OK;
}

static ueec_elf_status decode_symbol(
    const symbol_context *context,
    uint64_t symbol_index,
    ueec_elf_symbol *result
)
{
    if (symbol_index >= context->table.count)
        return UEEC_ELF_INVALID_SYMBOL_INDEX;

    size_t offset = (size_t)(
        symbol_index * context->table.entry_size
    );

    const uint8_t *entry =
        context->payload.data + offset;

    bool le = context->little;

    ueec_elf_symbol symbol = {0};

    symbol.name = (uint32_t)
        ueec_elf_read_uint(entry, 4, le);

    if (context->elf64) {
        symbol.info = entry[4];
        symbol.other = entry[5];

        symbol.section_index = (uint16_t)
            ueec_elf_read_uint(entry + 6, 2, le);

        symbol.value =
            ueec_elf_read_uint(entry + 8, 8, le);

        symbol.size =
            ueec_elf_read_uint(entry + 16, 8, le);
    } else {
        symbol.value =
            ueec_elf_read_uint(entry + 4, 4, le);

        symbol.size =
            ueec_elf_read_uint(entry + 8, 4, le);

        symbol.info = entry[12];
        symbol.other = entry[13];

        symbol.section_index = (uint16_t)
            ueec_elf_read_uint(entry + 14, 2, le);
    }

    if (symbol.section_index == SHN_XINDEX)
        return UEEC_ELF_UNSUPPORTED_EXTENDED_INDEX;

    if (symbol.section_index != SHN_UNDEF &&
        symbol.section_index < SHN_LORESERVE &&
        symbol.section_index >= context->section_count)
        return UEEC_ELF_INVALID_SYMBOL_SECTION;

    *result = symbol;

    return UEEC_ELF_OK;
}

ueec_elf_status ueec_elf_get_symbol_table(
    const uint8_t *data,
    size_t size,
    uint64_t table_index,
    ueec_elf_symbol_table *result
)
{
    if (!data || !result)
        return UEEC_ELF_INVALID_ARGUMENT;

    symbol_context context;

    ueec_elf_status status = parse_table(
        data, size, table_index, &context
    );

    if (status != UEEC_ELF_OK)
        return status;

    *result = context.table;

    return UEEC_ELF_OK;
}

ueec_elf_status ueec_elf_parse_symbol(
    const uint8_t *data,
    size_t size,
    uint64_t table_index,
    uint64_t symbol_index,
    ueec_elf_symbol *result
)
{
    if (!data || !result)
        return UEEC_ELF_INVALID_ARGUMENT;

    symbol_context context;

    ueec_elf_status status = parse_table(
        data, size, table_index, &context
    );

    if (status != UEEC_ELF_OK)
        return status;

    return decode_symbol(
        &context, symbol_index, result
    );
}

ueec_elf_status ueec_elf_get_symbol_name(
    const uint8_t *data,
    size_t size,
    uint64_t table_index,
    uint64_t symbol_index,
    ueec_elf_string_view *result
)
{
    if (!data || !result)
        return UEEC_ELF_INVALID_ARGUMENT;

    symbol_context context;

    ueec_elf_status status = parse_table(
        data, size, table_index, &context
    );

    if (status != UEEC_ELF_OK)
        return status;

    ueec_elf_symbol symbol;

    status = decode_symbol(
        &context, symbol_index, &symbol
    );

    if (status != UEEC_ELF_OK)
        return status;

    return ueec_elf_get_string(
        data,
        size,
        context.table.string_table_index,
        symbol.name,
        result
    );
}

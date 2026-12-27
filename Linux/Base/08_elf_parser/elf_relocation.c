#include "elf_relocation.h"
#include "elf_header.h"
#include "elf_bytes.h"

#include <elf.h>

typedef struct {
    ueec_elf_relocation_table table;
    ueec_elf_payload payload;
    uint64_t symbol_count;
    bool elf64;
    bool little;
} relocation_context;

static int64_t decode_addend(
    const uint8_t *data,
    size_t width,
    bool little
)
{
    uint64_t raw =
        ueec_elf_read_uint(data, width, little);

    uint64_t maximum =
        width == 8 ? UINT64_MAX : UINT32_MAX;

    if (raw <= (maximum >> 1))
        return (int64_t)raw;

    return -1 - (int64_t)(maximum - raw);
}

static ueec_elf_status parse_table(
    const uint8_t *data,
    size_t size,
    uint64_t table_index,
    relocation_context *result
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

    if (section.type != SHT_REL &&
        section.type != SHT_RELA)
        return UEEC_ELF_INVALID_RELOCATION_TABLE;

    bool elf64 =
        header.ident.elf_class == ELFCLASS64;

    bool little =
        header.ident.encoding == ELFDATA2LSB;

    bool has_addend =
        section.type == SHT_RELA;

    uint64_t expected_size;

    if (elf64)
        expected_size = has_addend ? 24 : 16;
    else
        expected_size = has_addend ? 12 : 8;

    if (section.entry_size != expected_size ||
        section.size % expected_size != 0)
        return UEEC_ELF_INVALID_RELOCATION_TABLE;

    if (section.link == SHN_UNDEF ||
        section.link >= sections.count)
        return UEEC_ELF_INVALID_RELOCATION_TABLE;

    if (section.info >= sections.count)
        return UEEC_ELF_INVALID_RELOCATION_TARGET;

    if (header.type == ET_REL &&
        section.info == SHN_UNDEF)
        return UEEC_ELF_INVALID_RELOCATION_TARGET;

    ueec_elf_symbol_table symbols;

    status = ueec_elf_get_symbol_table(
        data, size, section.link, &symbols
    );

    if (status != UEEC_ELF_OK)
        return status;

    ueec_elf_payload payload;

    status = ueec_elf_get_section_payload(
        data, size, table_index, &payload
    );

    if (status != UEEC_ELF_OK)
        return status;

    if (payload.kind != UEEC_ELF_PAYLOAD_FILE)
        return UEEC_ELF_INVALID_RELOCATION_TABLE;

    const relocation_context context = {
        .table = {
            .section_index = table_index,
            .symbol_table_index = section.link,
            .target_section_index = section.info,
            .count = section.size / expected_size,
            .entry_size = expected_size,
            .has_addend = has_addend
        },
        .payload = payload,
        .symbol_count = symbols.count,
        .elf64 = elf64,
        .little = little
    };

    *result = context;

    return UEEC_ELF_OK;
}

ueec_elf_status ueec_elf_get_relocation_table(
    const uint8_t *data,
    size_t size,
    uint64_t table_index,
    ueec_elf_relocation_table *result
)
{
    if (!data || !result)
        return UEEC_ELF_INVALID_ARGUMENT;

    relocation_context context;

    ueec_elf_status status = parse_table(
        data, size, table_index, &context
    );

    if (status != UEEC_ELF_OK)
        return status;

    *result = context.table;

    return UEEC_ELF_OK;
}

ueec_elf_status ueec_elf_parse_relocation(
    const uint8_t *data,
    size_t size,
    uint64_t table_index,
    uint64_t relocation_index,
    ueec_elf_relocation *result
)
{
    if (!data || !result)
        return UEEC_ELF_INVALID_ARGUMENT;

    relocation_context context;

    ueec_elf_status status = parse_table(
        data, size, table_index, &context
    );

    if (status != UEEC_ELF_OK)
        return status;

    if (relocation_index >= context.table.count)
        return UEEC_ELF_INVALID_RELOCATION_INDEX;

    size_t position = (size_t)(
        relocation_index * context.table.entry_size
    );

    const uint8_t *entry =
        context.payload.data + position;

    const size_t width = context.elf64 ? 8 : 4;

    ueec_elf_relocation relocation = {
        .offset = ueec_elf_read_uint(
            entry, width, context.little
        ),
        .info = ueec_elf_read_uint(
            entry + width, width, context.little
        ),
        .has_addend = context.table.has_addend,
        .addend = 0
    };

    if (context.elf64) {
        relocation.symbol_index =
            (uint32_t)(relocation.info >> 32);

        relocation.type =
            (uint32_t)relocation.info;
    } else {
        relocation.symbol_index =
            (uint32_t)(relocation.info >> 8);

        relocation.type =
            (uint32_t)(relocation.info & 0xFF);
    }

    if (relocation.symbol_index >= context.symbol_count)
        return UEEC_ELF_INVALID_RELOCATION_SYMBOL;

    if (relocation.has_addend) {
        relocation.addend = decode_addend(
            entry + 2 * width,
            width,
            context.little
        );
    }

    *result = relocation;

    return UEEC_ELF_OK;
}

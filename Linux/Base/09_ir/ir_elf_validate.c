#include "ir_elf_validate.h"

#include <elf.h>
#include <stdbool.h>
#include <string.h>

static ueec_ir_status elf_result(
    ueec_ir_validation_result *result,
    ueec_ir_status status,
    ueec_ir_validation_entity entity,
    size_t index,
    uint64_t id
)
{
    if (result) {

        *result = (ueec_ir_validation_result){
            .status = status,
            .entity = entity,
            .index = index,
            .id = id
        };
    }

    return status;
}

ueec_ir_section_kind ueec_ir_elf_section_kind(
    uint32_t source_type,
    uint64_t source_flags
)
{
    switch (source_type) {

    case SHT_NULL:
        return UEEC_IR_SECTION_INACTIVE;

    case SHT_NOBITS:
        return UEEC_IR_SECTION_BSS;

    case SHT_SYMTAB:
    case SHT_DYNSYM:
    case SHT_STRTAB:
    case SHT_REL:
    case SHT_RELA:
    case SHT_NOTE:
    case SHT_GROUP:
    case SHT_SYMTAB_SHNDX:
    case SHT_DYNAMIC:
    case SHT_HASH:

        return UEEC_IR_SECTION_METADATA;

    case SHT_PROGBITS:

        if (!(source_flags & SHF_ALLOC))
            return UEEC_IR_SECTION_METADATA;

        if (source_flags & SHF_EXECINSTR)
            return UEEC_IR_SECTION_CODE;

        if (source_flags & SHF_WRITE)
            return UEEC_IR_SECTION_DATA;

        return UEEC_IR_SECTION_RODATA;

    default:
        return UEEC_IR_SECTION_OTHER;
    }
}

uint32_t ueec_ir_elf_section_attributes(
    uint32_t source_type,
    uint64_t source_flags
)
{
    if (source_type == SHT_NULL)
        return 0;

    uint32_t attributes = 0;

    if (source_flags & SHF_ALLOC)
        attributes |= UEEC_IR_SECTION_ALLOC;

    if (source_flags & SHF_WRITE)
        attributes |= UEEC_IR_SECTION_WRITE;

    if (source_flags & SHF_EXECINSTR)
        attributes |= UEEC_IR_SECTION_EXEC;

    if (source_flags & SHF_TLS)
        attributes |= UEEC_IR_SECTION_TLS;

    return attributes;
}

static bool string_table_view(
    const ueec_ir_section *section,
    ueec_ir_payload_view *view
)
{
    const ueec_ir_section_desc *desc =
        ueec_ir_section_get_desc(section);

    if (!desc ||
        desc->source_type != SHT_STRTAB)
        return false;

    if (ueec_ir_payload_get(
            ueec_ir_section_get_payload(section),
            view
        ) != UEEC_IR_OK)
        return false;

    return view->kind == UEEC_IR_PAYLOAD_FILE &&
           view->data != NULL &&
           view->file_size != 0 &&
           view->data[0] == 0 &&
           view->data[view->file_size - 1] == 0;
}

static bool string_matches(
    const ueec_ir_payload_view *strings,
    uint64_t offset,
    ueec_ir_name_view name
)
{
    if (!name.data ||
        offset >= strings->file_size)
        return false;

    const uint8_t *start =
        strings->data + (size_t)offset;

    size_t available =
        strings->file_size - (size_t)offset;

    const uint8_t *end =
        memchr(start, 0, available);

    if (!end)
        return false;

    size_t length = (size_t)(end - start);

    return name.length == length &&
           memcmp(name.data, start, length) == 0;
}

static bool valid_source_table(
    const ueec_ir_source *source,
    size_t count
)
{
    const ueec_ir_elf_source *elf = &source->elf;

    bool elf64 =
        elf->elf_class == ELFCLASS64;

    uint64_t header_size =
        elf64 ? 64 : 52;

    uint16_t entry_size =
        elf64 ? 64 : 40;

    if (source->file_size < header_size ||
        elf->section_count != count)
        return false;

    if (!elf64 &&
        (elf->entry > UINT32_MAX ||
         elf->section_table_offset > UINT32_MAX))
        return false;

    if (count == 0)

        return elf->section_table_offset == 0 &&
               elf->section_entry_size == 0 &&
               elf->section_name_table_index == SHN_UNDEF;

    if (elf->section_count >= SHN_LORESERVE ||
        elf->section_entry_size != entry_size ||
        elf->section_table_offset < header_size ||
        elf->section_table_offset > source->file_size)
        return false;

    if (elf->section_count >
        (source->file_size -
         elf->section_table_offset) / entry_size)
        return false;

    if (elf->section_name_table_index != SHN_UNDEF &&
        elf->section_name_table_index >= elf->section_count)
        return false;

    return true;
}

ueec_ir_status ueec_ir_validate_elf_sections(
    const ueec_ir_module *module,
    ueec_ir_validation_result *result
)
{
    ueec_ir_status status =
        ueec_ir_validate_module_sections(
            module, result
        );

    if (status != UEEC_IR_OK)
        return status;

    const ueec_ir_source *source =
        ueec_ir_module_source(module);

    const ueec_ir_elf_source *elf =
        &source->elf;

    size_t count =
        ueec_ir_module_section_count(module);

    if (!valid_source_table(source, count))

        return elf_result(
            result,
            UEEC_IR_INVALID_ELF_METADATA,
            UEEC_IR_VALIDATION_MODULE,
            SIZE_MAX, 0
        );

    ueec_ir_payload_view strings = {0};

    bool has_names =
        elf->section_name_table_index != SHN_UNDEF;

    if (has_names) {

        const ueec_ir_section *table =
            ueec_ir_module_find_source_section(
                module,
                elf->section_name_table_index
            );

        if (!string_table_view(table, &strings))

            return elf_result(
                result,
                UEEC_IR_INVALID_ELF_METADATA,
                UEEC_IR_VALIDATION_MODULE,
                SIZE_MAX, 0
            );
    }

    for (size_t i = 0; i < count; ++i) {

        const ueec_ir_section *section =
            ueec_ir_module_section_at(module, i);

        const ueec_ir_section_desc *desc =
            ueec_ir_section_get_desc(section);

        if (desc->source_index >= elf->section_count ||
            (desc->source_index == 0 &&
             desc->source_type != SHT_NULL))

            return elf_result(
                result,
                UEEC_IR_INVALID_ELF_METADATA,
                UEEC_IR_VALIDATION_SECTION,
                i, desc->id
            );

        if (elf->elf_class == ELFCLASS32 &&
            (desc->source_flags > UINT32_MAX ||
             desc->source_address > UINT32_MAX ||
             desc->source_file_offset > UINT32_MAX ||
             desc->source_size > UINT32_MAX ||
             desc->alignment > UINT32_MAX ||
             desc->source_entry_size > UINT32_MAX))

            return elf_result(
                result,
                UEEC_IR_INVALID_ELF_METADATA,
                UEEC_IR_VALIDATION_SECTION,
                i, desc->id
            );

        if (desc->source_type != SHT_NULL &&
            (desc->source_flags & SHF_COMPRESSED))

            return elf_result(
                result,
                UEEC_IR_UNSUPPORTED_SOURCE,
                UEEC_IR_VALIDATION_SECTION,
                i, desc->id
            );

        if (desc->kind !=
                ueec_ir_elf_section_kind(
                    desc->source_type,
                    desc->source_flags
                ) ||
            desc->attributes !=
                ueec_ir_elf_section_attributes(
                    desc->source_type,
                    desc->source_flags
                ))

            return elf_result(
                result,
                UEEC_IR_INVALID_ELF_METADATA,
                UEEC_IR_VALIDATION_SECTION,
                i, desc->id
            );

        ueec_ir_payload_view payload;

        status = ueec_ir_payload_get(
            ueec_ir_section_get_payload(section),
            &payload
        );

        if (status != UEEC_IR_OK)

            return elf_result(
                result, status,
                UEEC_IR_VALIDATION_SECTION,
                i, desc->id
            );

        bool valid = true;

        if (desc->source_type == SHT_NULL) {

            valid =
                payload.kind == UEEC_IR_PAYLOAD_NONE;

        } else if (desc->source_type == SHT_NOBITS) {

            valid =
                payload.kind == UEEC_IR_PAYLOAD_ZERO_FILL &&
                payload.logical_size == desc->source_size;

        } else {

            valid =
                payload.kind == UEEC_IR_PAYLOAD_FILE &&
                (uint64_t)payload.file_size ==
                    desc->source_size &&
                desc->source_file_offset <= source->file_size &&
                desc->source_size <=
                    source->file_size -
                    desc->source_file_offset;
        }

        if (!valid)

            return elf_result(
                result,
                UEEC_IR_INVALID_ELF_METADATA,
                UEEC_IR_VALIDATION_SECTION,
                i, desc->id
            );

        ueec_ir_name_view name =
            ueec_ir_section_get_name(section);

        if (has_names) {

            valid = string_matches(
                &strings,
                desc->source_name_offset,
                name
            );

        } else {

            valid =
                desc->source_name_offset == 0 &&
                name.data == NULL &&
                name.length == 0;
        }

        if (!valid)

            return elf_result(
                result,
                UEEC_IR_INVALID_ELF_METADATA,
                UEEC_IR_VALIDATION_SECTION,
                i, desc->id
            );
    }

    return elf_result(
        result,
        UEEC_IR_OK,
        UEEC_IR_VALIDATION_NONE,
        SIZE_MAX, 0
    );
}

ueec_ir_symbol_state ueec_ir_elf_symbol_state(
    uint64_t source_section_index
)
{
    if (source_section_index == SHN_UNDEF)
        return UEEC_IR_SYMBOL_UNDEFINED;

    if (source_section_index == SHN_ABS)
        return UEEC_IR_SYMBOL_ABSOLUTE;

    if (source_section_index == SHN_COMMON)
        return UEEC_IR_SYMBOL_COMMON;

    if (source_section_index < SHN_LORESERVE)
        return UEEC_IR_SYMBOL_SECTION_RELATIVE;

    return UEEC_IR_SYMBOL_RESERVED;
}

ueec_ir_symbol_binding ueec_ir_elf_symbol_binding(
    uint8_t source_info
)
{
    switch (source_info >> 4) {

    case STB_LOCAL:
        return UEEC_IR_SYMBOL_BIND_LOCAL;

    case STB_GLOBAL:
        return UEEC_IR_SYMBOL_BIND_GLOBAL;

    case STB_WEAK:
        return UEEC_IR_SYMBOL_BIND_WEAK;

    case STB_GNU_UNIQUE:
        return UEEC_IR_SYMBOL_BIND_UNIQUE;

    default:
        return UEEC_IR_SYMBOL_BIND_UNKNOWN;
    }
}

ueec_ir_symbol_type ueec_ir_elf_symbol_type(
    uint8_t source_info
)
{
    switch (source_info & 0x0F) {

    case STT_NOTYPE:
        return UEEC_IR_SYMBOL_TYPE_NOTYPE;

    case STT_OBJECT:
        return UEEC_IR_SYMBOL_TYPE_OBJECT;

    case STT_FUNC:
        return UEEC_IR_SYMBOL_TYPE_FUNC;

    case STT_SECTION:
        return UEEC_IR_SYMBOL_TYPE_SECTION;

    case STT_FILE:
        return UEEC_IR_SYMBOL_TYPE_FILE;

    case STT_COMMON:
        return UEEC_IR_SYMBOL_TYPE_COMMON;

    case STT_TLS:
        return UEEC_IR_SYMBOL_TYPE_TLS;

    case STT_GNU_IFUNC:
        return UEEC_IR_SYMBOL_TYPE_IFUNC;

    default:
        return UEEC_IR_SYMBOL_TYPE_UNKNOWN;
    }
}

ueec_ir_symbol_visibility ueec_ir_elf_symbol_visibility(
    uint8_t source_other
)
{
    switch (source_other & 3u) {

    case STV_DEFAULT:
        return UEEC_IR_SYMBOL_VIS_DEFAULT;

    case STV_INTERNAL:
        return UEEC_IR_SYMBOL_VIS_INTERNAL;

    case STV_HIDDEN:
        return UEEC_IR_SYMBOL_VIS_HIDDEN;

    case STV_PROTECTED:
        return UEEC_IR_SYMBOL_VIS_PROTECTED;

    default:
        return UEEC_IR_SYMBOL_VIS_UNKNOWN;
    }
}

static uint64_t read_uint(
    const uint8_t *data,
    size_t width,
    bool little
)
{
    uint64_t value = 0;

    for (size_t i = 0; i < width; ++i) {

        if (little)
            value |= (uint64_t)data[i] << (8 * i);
        else
            value = (value << 8) | data[i];
    }

    return value;
}

static bool is_symbol_table(uint32_t type)
{
    return type == SHT_SYMTAB ||
           type == SHT_DYNSYM;
}

static ueec_ir_status validate_elf_symbol_record(
    const ueec_ir_module *module,
    const ueec_ir_symbol *symbol
)
{
    const ueec_ir_symbol_desc *desc =
        ueec_ir_symbol_get_desc(symbol);

    const ueec_ir_elf_source *elf =
        &ueec_ir_module_source(module)->elf;

    bool elf64 =
        elf->elf_class == ELFCLASS64;

    bool little =
        elf->encoding == ELFDATA2LSB;

    size_t entry_size = elf64 ? 24 : 16;

    const ueec_ir_section *table =
        ueec_ir_module_find_section(
            module, desc->table_section_id
        );

    const ueec_ir_section_desc *table_desc =
        ueec_ir_section_get_desc(table);

    if (!table_desc ||
        !is_symbol_table(table_desc->source_type))
        return UEEC_IR_INVALID_ELF_METADATA;

    ueec_ir_payload_view payload;

    if (ueec_ir_payload_get(
            ueec_ir_section_get_payload(table),
            &payload
        ) != UEEC_IR_OK)
        return UEEC_IR_INVALID_ELF_METADATA;

    if (desc->source_index >=
        payload.file_size / entry_size)
        return UEEC_IR_INVALID_ELF_METADATA;

    const uint8_t *entry =
        payload.data +
        (size_t)desc->source_index * entry_size;

    uint32_t name_offset =
        (uint32_t)read_uint(entry, 4, little);

    uint8_t info;
    uint8_t other;

    uint64_t section_index;
    uint64_t value;
    uint64_t size;

    if (elf64) {

        info = entry[4];
        other = entry[5];

        section_index =
            read_uint(entry + 6, 2, little);

        value =
            read_uint(entry + 8, 8, little);

        size =
            read_uint(entry + 16, 8, little);

    } else {

        value =
            read_uint(entry + 4, 4, little);

        size =
            read_uint(entry + 8, 4, little);

        info = entry[12];
        other = entry[13];

        section_index =
            read_uint(entry + 14, 2, little);
    }

    if (section_index == SHN_XINDEX)
        return UEEC_IR_UNSUPPORTED_SOURCE;

    if (desc->source_name_offset != name_offset ||
        desc->source_info != info ||
        desc->source_other != other ||
        desc->source_section_index != section_index ||
        desc->value != value ||
        desc->size != size)
        return UEEC_IR_INVALID_ELF_METADATA;

    if (desc->state !=
            ueec_ir_elf_symbol_state(section_index) ||
        desc->binding !=
            ueec_ir_elf_symbol_binding(info) ||
        desc->type !=
            ueec_ir_elf_symbol_type(info) ||
        desc->visibility !=
            ueec_ir_elf_symbol_visibility(other))
        return UEEC_IR_INVALID_ELF_METADATA;

    bool local =
        (info >> 4) == STB_LOCAL;

    if (local !=
        (desc->source_index < table_desc->source_info))
        return UEEC_IR_INVALID_ELF_METADATA;

    if (desc->source_index == 0 &&
        (name_offset != 0 ||
         info != 0 ||
         other != 0 ||
         section_index != SHN_UNDEF ||
         value != 0 ||
         size != 0))
        return UEEC_IR_INVALID_ELF_METADATA;

    const ueec_ir_section *string_table =
        ueec_ir_module_find_source_section(
            module, table_desc->source_link
        );

    ueec_ir_payload_view strings;

    if (!string_table_view(
            string_table, &strings
        ) ||
        !string_matches(
            &strings, name_offset,
            ueec_ir_symbol_get_name(symbol)
        ))
        return UEEC_IR_INVALID_ELF_METADATA;

    return UEEC_IR_OK;
}

ueec_ir_status ueec_ir_validate_elf_symbols(
    const ueec_ir_module *module,
    ueec_ir_validation_result *result
)
{
    ueec_ir_status status =
        ueec_ir_validate_module(
            module, result
        );

    if (status != UEEC_IR_OK)
        return status;

    status = ueec_ir_validate_elf_sections(
        module, result
    );

    if (status != UEEC_IR_OK)
        return status;

    const ueec_ir_elf_source *elf =
        &ueec_ir_module_source(module)->elf;

    size_t entry_size =
        elf->elf_class == ELFCLASS64 ? 24 : 16;

    size_t expected_symbols = 0;

    size_t section_count =
        ueec_ir_module_section_count(module);

    for (size_t i = 0;
         i < section_count;
         ++i) {

        const ueec_ir_section *section =
            ueec_ir_module_section_at(
                module, i
            );

        const ueec_ir_section_desc *desc =
            ueec_ir_section_get_desc(section);

        if (!is_symbol_table(desc->source_type))
            continue;

        if (desc->source_entry_size != entry_size ||
            desc->source_size == 0 ||
            desc->source_size % entry_size != 0)

            return elf_result(
                result,
                UEEC_IR_INVALID_ELF_METADATA,
                UEEC_IR_VALIDATION_SECTION,
                i, desc->id
            );

        uint64_t count =
            desc->source_size / entry_size;

        if (desc->source_info == 0 ||
            desc->source_info > count ||
            desc->source_link == SHN_UNDEF)

            return elf_result(
                result,
                UEEC_IR_INVALID_ELF_METADATA,
                UEEC_IR_VALIDATION_SECTION,
                i, desc->id
            );

        ueec_ir_payload_view strings;

        if (!string_table_view(
                ueec_ir_module_find_source_section(
                    module, desc->source_link
                ),
                &strings
            ))

            return elf_result(
                result,
                UEEC_IR_INVALID_ELF_METADATA,
                UEEC_IR_VALIDATION_SECTION,
                i, desc->id
            );

        if (count >
            UEEC_IR_MAX_SYMBOLS - expected_symbols)

            return elf_result(
                result,
                UEEC_IR_LIMIT_EXCEEDED,
                UEEC_IR_VALIDATION_SECTION,
                i, desc->id
            );

        expected_symbols += (size_t)count;
    }

    size_t symbol_count =
        ueec_ir_module_symbol_count(module);

    if (expected_symbols != symbol_count)

        return elf_result(
            result,
            UEEC_IR_INVALID_ELF_METADATA,
            UEEC_IR_VALIDATION_MODULE,
            SIZE_MAX, 0
        );

    for (size_t i = 0;
         i < symbol_count;
         ++i) {

        const ueec_ir_symbol *symbol =
            ueec_ir_module_symbol_at(module, i);

        const ueec_ir_symbol_desc *desc =
            ueec_ir_symbol_get_desc(symbol);

        status = validate_elf_symbol_record(
            module, symbol
        );

        if (status != UEEC_IR_OK)

            return elf_result(
                result, status,
                UEEC_IR_VALIDATION_SYMBOL,
                i, desc->id
            );
    }

    return elf_result(
        result,
        UEEC_IR_OK,
        UEEC_IR_VALIDATION_NONE,
        SIZE_MAX, 0
    );
}

static bool is_relocation_table(uint32_t type)
{
    return type == SHT_REL ||
           type == SHT_RELA;
}

static size_t relocation_entry_size(
    bool elf64,
    bool explicit_addend
)
{
    if (elf64)
        return explicit_addend ? 24 : 16;

    return explicit_addend ? 12 : 8;
}

static int64_t read_signed_addend(
    const uint8_t *data,
    size_t width,
    bool little
)
{
    uint64_t value =
        read_uint(data, width, little);

    uint64_t maximum =
        width == 8 ? UINT64_MAX : UINT32_MAX;

    if (value <= (maximum >> 1))
        return (int64_t)value;

    return -1 - (int64_t)(maximum - value);
}

static ueec_ir_status validate_elf_relocation_record(
    const ueec_ir_module *module,
    const ueec_ir_relocation *relocation
)
{
    const ueec_ir_relocation_desc *desc =
        ueec_ir_relocation_get_desc(relocation);

    const ueec_ir_elf_source *elf =
        &ueec_ir_module_source(module)->elf;

    bool elf64 =
        elf->elf_class == ELFCLASS64;

    bool little =
        elf->encoding == ELFDATA2LSB;

    const ueec_ir_section *table =
        ueec_ir_module_find_section(
            module, desc->table_section_id
        );

    const ueec_ir_section_desc *table_desc =
        ueec_ir_section_get_desc(table);

    if (!table_desc ||
        !is_relocation_table(table_desc->source_type))
        return UEEC_IR_INVALID_ELF_METADATA;

    bool explicit_addend =
        table_desc->source_type == SHT_RELA;

    size_t entry_size =
        relocation_entry_size(
            elf64, explicit_addend
        );

    ueec_ir_payload_view payload;

    if (ueec_ir_payload_get(
            ueec_ir_section_get_payload(table),
            &payload
        ) != UEEC_IR_OK)
        return UEEC_IR_INVALID_ELF_METADATA;

    if (desc->source_index >=
        payload.file_size / entry_size)
        return UEEC_IR_INVALID_ELF_METADATA;

    const uint8_t *entry =
        payload.data +
        (size_t)desc->source_index * entry_size;

    size_t width = elf64 ? 8 : 4;

    uint64_t offset =
        read_uint(entry, width, little);

    uint64_t info =
        read_uint(entry + width, width, little);

    uint64_t symbol_index =
        elf64 ? info >> 32 : info >> 8;

    uint32_t type =
        elf64
        ? (uint32_t)info
        : (uint32_t)(info & 0xFF);

    if (desc->offset != offset ||
        desc->source_info != info ||
        desc->source_symbol_index != symbol_index ||
        desc->type != type)
        return UEEC_IR_INVALID_ELF_METADATA;

    ueec_ir_relocation_addend_kind expected_kind =
        explicit_addend
        ? UEEC_IR_RELOC_ADDEND_EXPLICIT
        : UEEC_IR_RELOC_ADDEND_IMPLICIT;

    int64_t addend =
        explicit_addend
        ? read_signed_addend(
            entry + 2 * width,
            width, little
          )
        : 0;

    if (desc->addend_kind != expected_kind ||
        desc->addend != addend)
        return UEEC_IR_INVALID_ELF_METADATA;

    return UEEC_IR_OK;
}

ueec_ir_status ueec_ir_validate_elf_module(
    const ueec_ir_module *module,
    ueec_ir_validation_result *result
)
{
    ueec_ir_status status =
        ueec_ir_validate_elf_symbols(
            module, result
        );

    if (status != UEEC_IR_OK)
        return status;

    const ueec_ir_elf_source *elf =
        &ueec_ir_module_source(module)->elf;

    bool elf64 =
        elf->elf_class == ELFCLASS64;

    size_t expected_relocations = 0;

    size_t section_count =
        ueec_ir_module_section_count(module);

    for (size_t i = 0;
         i < section_count;
         ++i) {

        const ueec_ir_section_desc *desc =
            ueec_ir_section_get_desc(
                ueec_ir_module_section_at(
                    module, i
                )
            );

#ifdef SHT_RELR
        if (desc->source_type == SHT_RELR)

            return elf_result(
                result,
                UEEC_IR_UNSUPPORTED_SOURCE,
                UEEC_IR_VALIDATION_SECTION,
                i, desc->id
            );
#endif

        if (!is_relocation_table(desc->source_type))
            continue;

        bool explicit_addend =
            desc->source_type == SHT_RELA;

        size_t entry_size =
            relocation_entry_size(
                elf64, explicit_addend
            );

        if (desc->source_entry_size != entry_size ||
            desc->source_size % entry_size != 0 ||
            desc->source_link == SHN_UNDEF ||
            desc->source_info == SHN_UNDEF)

            return elf_result(
                result,
                UEEC_IR_INVALID_ELF_METADATA,
                UEEC_IR_VALIDATION_SECTION,
                i, desc->id
            );

        const ueec_ir_section_desc *symbol_table =
            ueec_ir_section_get_desc(
                ueec_ir_module_find_source_section(
                    module, desc->source_link
                )
            );

        const ueec_ir_section_desc *target =
            ueec_ir_section_get_desc(
                ueec_ir_module_find_source_section(
                    module, desc->source_info
                )
            );

        if (!symbol_table ||
            !is_symbol_table(symbol_table->source_type) ||
            !target ||
            target->source_type == SHT_NULL)

            return elf_result(
                result,
                UEEC_IR_INVALID_ELF_METADATA,
                UEEC_IR_VALIDATION_SECTION,
                i, desc->id
            );

        uint64_t count =
            desc->source_size / entry_size;

        if (count >
            UEEC_IR_MAX_RELOCATIONS -
            expected_relocations)

            return elf_result(
                result,
                UEEC_IR_LIMIT_EXCEEDED,
                UEEC_IR_VALIDATION_SECTION,
                i, desc->id
            );

        expected_relocations += (size_t)count;
    }

    size_t relocation_count =
        ueec_ir_module_relocation_count(module);

    if (expected_relocations != relocation_count)

        return elf_result(
            result,
            UEEC_IR_INVALID_ELF_METADATA,
            UEEC_IR_VALIDATION_MODULE,
            SIZE_MAX, 0
        );

    for (size_t i = 0;
         i < relocation_count;
         ++i) {

        const ueec_ir_relocation *relocation =
            ueec_ir_module_relocation_at(
                module, i
            );

        const ueec_ir_relocation_desc *desc =
            ueec_ir_relocation_get_desc(relocation);

        status = validate_elf_relocation_record(
            module, relocation
        );

        if (status != UEEC_IR_OK)

            return elf_result(
                result, status,
                UEEC_IR_VALIDATION_RELOCATION,
                i, desc->id
            );
    }

    return elf_result(
        result,
        UEEC_IR_OK,
        UEEC_IR_VALIDATION_NONE,
        SIZE_MAX, 0
    );
}

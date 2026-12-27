#include "ir_elf_import.h"

#include "elf_header.h"
#include "elf_section.h"
#include "elf_payload.h"
#include "elf_string.h"
#include "elf_symbol.h"
#include "elf_relocation.h"

#include <elf.h>

static ueec_ir_status import_result(
    ueec_ir_import_result *diagnostic,
    ueec_ir_status status,
    ueec_elf_status elf_status,
    ueec_ir_import_phase phase,
    uint64_t section_index,
    uint64_t record_index
)
{
    if (diagnostic) {

        *diagnostic = (ueec_ir_import_result){
            .status = status,
            .elf_status = elf_status,
            .phase = phase,
            .source_section_index = section_index,
            .source_record_index = record_index,

            .validation = {
                .status = UEEC_IR_OK,
                .entity = UEEC_IR_VALIDATION_NONE,
                .index = SIZE_MAX,
                .id = 0
            }
        };
    }

    return status;
}

static ueec_ir_status parser_status(
    ueec_elf_status status
)
{
    switch (status) {

    case UEEC_ELF_OK:
        return UEEC_IR_OK;

    case UEEC_ELF_UNSUPPORTED_EXTENDED_INDEX:
    case UEEC_ELF_UNSUPPORTED_COMPRESSED_SECTION:
        return UEEC_IR_UNSUPPORTED_SOURCE;

    default:
        return UEEC_IR_INVALID_SOURCE;
    }
}

static ueec_ir_isa import_isa(
    const ueec_elf_header *header
)
{
    switch (header->machine) {

    case EM_386:
        return UEEC_IR_ISA_X86_32;

    case EM_X86_64:
        return UEEC_IR_ISA_X86_64;

    case EM_ARM:
        return UEEC_IR_ISA_ARM_32;

    case EM_AARCH64:
        return UEEC_IR_ISA_AARCH64;

    case EM_RISCV:

        return header->ident.elf_class == ELFCLASS64
            ? UEEC_IR_ISA_RISCV64
            : UEEC_IR_ISA_RISCV32;

    default:
        return UEEC_IR_ISA_UNKNOWN;
    }
}

static ueec_ir_status import_section(
    const uint8_t *data,
    size_t size,
    const ueec_elf_section_table *table,
    uint64_t index,
    ueec_ir_module *module,
    ueec_ir_import_result *diagnostic
)
{
    ueec_elf_section source_section;

    ueec_elf_status elf_status =
        ueec_elf_parse_section(
            data, size, index,
            &source_section
        );

    if (elf_status != UEEC_ELF_OK)

        return import_result(
            diagnostic,
            parser_status(elf_status),
            elf_status,
            UEEC_IR_IMPORT_SECTION,
            index, UINT64_MAX
        );

    ueec_elf_payload source_payload;

    elf_status = ueec_elf_get_section_payload(
        data, size, index,
        &source_payload
    );

    if (elf_status != UEEC_ELF_OK)

        return import_result(
            diagnostic,
            parser_status(elf_status),
            elf_status,
            UEEC_IR_IMPORT_SECTION,
            index, UINT64_MAX
        );

    ueec_elf_string_view name = {0};

    if (table->name_table_index != SHN_UNDEF) {

        elf_status = ueec_elf_get_section_name(
            data, size, index, &name
        );

        if (elf_status != UEEC_ELF_OK)

            return import_result(
                diagnostic,
                parser_status(elf_status),
                elf_status,
                UEEC_IR_IMPORT_SECTION,
                index, UINT64_MAX
            );
    }

    ueec_ir_payload_kind payload_kind;

    switch (source_payload.kind) {

    case UEEC_ELF_PAYLOAD_NONE:
        payload_kind = UEEC_IR_PAYLOAD_NONE;
        break;

    case UEEC_ELF_PAYLOAD_FILE:
        payload_kind = UEEC_IR_PAYLOAD_FILE;
        break;

    case UEEC_ELF_PAYLOAD_ZERO_FILL:
        payload_kind = UEEC_IR_PAYLOAD_ZERO_FILL;
        break;

    default:

        return import_result(
            diagnostic,
            UEEC_IR_INVALID_PAYLOAD,
            UEEC_ELF_OK,
            UEEC_IR_IMPORT_SECTION,
            index, UINT64_MAX
        );
    }

    const ueec_ir_section_desc desc = {
        .id = index + 1,
        .source_index = index,

        .kind = ueec_ir_elf_section_kind(
            source_section.type,
            source_section.flags
        ),

        .attributes = ueec_ir_elf_section_attributes(
            source_section.type,
            source_section.flags
        ),

        .alignment = source_section.alignment,

        .source_name_offset = source_section.name,
        .source_type = source_section.type,
        .source_flags = source_section.flags,
        .source_address = source_section.address,
        .source_file_offset = source_section.offset,
        .source_size = source_section.size,
        .source_link = source_section.link,
        .source_info = source_section.info,
        .source_entry_size = source_section.entry_size
    };

    ueec_ir_payload *payload = NULL;
    ueec_ir_section *section = NULL;

    ueec_ir_status status =
        ueec_ir_payload_create(
            payload_kind,
            source_payload.data,
            source_payload.file_size,
            source_payload.logical_size,
            &payload
        );

    if (status == UEEC_IR_OK)

        status = ueec_ir_section_create(
            &desc,
            name.data,
            name.length,
            &payload,
            &section
        );

    if (status == UEEC_IR_OK)

        status = ueec_ir_module_add_section(
            module, &section
        );

    ueec_ir_section_destroy(&section);
    ueec_ir_payload_destroy(&payload);

    if (status != UEEC_IR_OK)

        return import_result(
            diagnostic, status,
            UEEC_ELF_OK,
            UEEC_IR_IMPORT_SECTION,
            index, UINT64_MAX
        );

    return UEEC_IR_OK;
}

ueec_ir_status ueec_ir_import_elf_sections(
    const uint8_t *data,
    size_t size,
    const char *source_name,
    size_t source_name_length,
    ueec_ir_module **result,
    ueec_ir_import_result *diagnostic
)
{
    if (!data || !result || *result ||
        (!source_name && source_name_length != 0))

        return import_result(
            diagnostic,
            UEEC_IR_INVALID_ARGUMENT,
            UEEC_ELF_OK,
            UEEC_IR_IMPORT_INPUT,
            UINT64_MAX, UINT64_MAX
        );

    if (source_name_length == SIZE_MAX)

        return import_result(
            diagnostic,
            UEEC_IR_OVERFLOW,
            UEEC_ELF_OK,
            UEEC_IR_IMPORT_INPUT,
            UINT64_MAX, UINT64_MAX
        );

    if (size > UEEC_IR_MAX_ELF_INPUT_SIZE ||
        source_name_length > UEEC_IR_MAX_SOURCE_NAME)

        return import_result(
            diagnostic,
            UEEC_IR_LIMIT_EXCEEDED,
            UEEC_ELF_OK,
            UEEC_IR_IMPORT_INPUT,
            UINT64_MAX, UINT64_MAX
        );

    ueec_elf_header header;

    ueec_elf_status elf_status =
        ueec_elf_parse_header(
            data, size, &header
        );

    if (elf_status != UEEC_ELF_OK)

        return import_result(
            diagnostic,
            parser_status(elf_status),
            elf_status,
            UEEC_IR_IMPORT_HEADER,
            UINT64_MAX, UINT64_MAX
        );

    if (header.type != ET_REL)

        return import_result(
            diagnostic,
            UEEC_IR_UNSUPPORTED_SOURCE,
            UEEC_ELF_OK,
            UEEC_IR_IMPORT_HEADER,
            UINT64_MAX, UINT64_MAX
        );

    ueec_elf_section_table table;

    elf_status = ueec_elf_get_section_table(
        data, size, &table
    );

    if (elf_status != UEEC_ELF_OK)

        return import_result(
            diagnostic,
            parser_status(elf_status),
            elf_status,
            UEEC_IR_IMPORT_SECTION_TABLE,
            UINT64_MAX, UINT64_MAX
        );

    if (table.count > UEEC_IR_MAX_SECTIONS)

        return import_result(
            diagnostic,
            UEEC_IR_LIMIT_EXCEEDED,
            UEEC_ELF_OK,
            UEEC_IR_IMPORT_SECTION_TABLE,
            UINT64_MAX, UINT64_MAX
        );

    const ueec_ir_target target = {
        .isa = import_isa(&header),

        .data_endian =
            header.ident.encoding == ELFDATA2LSB
            ? UEEC_IR_ENDIAN_LITTLE
            : UEEC_IR_ENDIAN_BIG
    };

    const ueec_ir_source source = {
        .format = UEEC_IR_SOURCE_ELF,
        .file_size = size,

        .elf = {
            .elf_class = header.ident.elf_class,
            .encoding = header.ident.encoding,
            .ident_version = header.ident.version,
            .osabi = header.ident.osabi,
            .abi_version = header.ident.abi_version,

            .object_type = header.type,
            .machine = header.machine,

            .header_version = header.version,
            .flags = header.flags,
            .entry = header.entry,

            .section_table_offset = table.offset,
            .section_count = table.count,
            .section_name_table_index =
                table.name_table_index,

            .section_entry_size = table.entry_size
        }
    };

    ueec_ir_module *module = NULL;

    ueec_ir_status status =
        ueec_ir_module_create(
            &target, &source,
            source_name,
            source_name_length,
            &module
        );

    if (status != UEEC_IR_OK)

        return import_result(
            diagnostic, status,
            UEEC_ELF_OK,
            UEEC_IR_IMPORT_MODULE,
            UINT64_MAX, UINT64_MAX
        );

    for (uint64_t i = 0; i < table.count; ++i) {

        status = import_section(
            data, size, &table,
            i, module, diagnostic
        );

        if (status != UEEC_IR_OK) {

            ueec_ir_module_destroy(&module);

            return status;
        }
    }

    ueec_ir_validation_result validation;

    status = ueec_ir_validate_elf_sections(
        module, &validation
    );

    if (status != UEEC_IR_OK) {

        ueec_ir_module_destroy(&module);

        import_result(
            diagnostic, status,
            UEEC_ELF_OK,
            UEEC_IR_IMPORT_VALIDATION,
            UINT64_MAX, UINT64_MAX
        );

        if (diagnostic)
            diagnostic->validation = validation;

        return status;
    }

    *result = module;

    return import_result(
        diagnostic,
        UEEC_IR_OK,
        UEEC_ELF_OK,
        UEEC_IR_IMPORT_NONE,
        UINT64_MAX, UINT64_MAX
    );
}

static ueec_ir_status import_symbol(
    const uint8_t *data,
    size_t size,
    uint64_t table_section_id,
    uint64_t source_table_index,
    uint64_t source_index,
    ueec_ir_module *module,
    ueec_ir_import_result *diagnostic
)
{
    ueec_elf_symbol raw;

    ueec_elf_status elf_status =
        ueec_elf_parse_symbol(
            data, size,
            source_table_index,
            source_index,
            &raw
        );

    if (elf_status != UEEC_ELF_OK)

        return import_result(
            diagnostic,
            parser_status(elf_status),
            elf_status,
            UEEC_IR_IMPORT_SYMBOL,
            source_table_index,
            source_index
        );

    ueec_elf_string_view name;

    elf_status = ueec_elf_get_symbol_name(
        data, size,
        source_table_index,
        source_index,
        &name
    );

    if (elf_status != UEEC_ELF_OK)

        return import_result(
            diagnostic,
            parser_status(elf_status),
            elf_status,
            UEEC_IR_IMPORT_SYMBOL,
            source_table_index,
            source_index
        );

    ueec_ir_symbol_state state =
        ueec_ir_elf_symbol_state(
            raw.section_index
        );

    uint64_t section_id = 0;

    if (state == UEEC_IR_SYMBOL_SECTION_RELATIVE) {

        const ueec_ir_section_desc *section =
            ueec_ir_section_get_desc(
                ueec_ir_module_find_source_section(
                    module,
                    raw.section_index
                )
            );

        if (!section)

            return import_result(
                diagnostic,
                UEEC_IR_INVALID_SYMBOL_REFERENCE,
                UEEC_ELF_OK,
                UEEC_IR_IMPORT_SYMBOL,
                source_table_index,
                source_index
            );

        section_id = section->id;
    }

    const ueec_ir_symbol_desc desc = {
        .id =
            (uint64_t)ueec_ir_module_symbol_count(module)
            + 1,

        .table_section_id = table_section_id,
        .source_table_index = source_table_index,
        .source_index = source_index,

        .state = state,

        .binding =
            ueec_ir_elf_symbol_binding(raw.info),

        .type =
            ueec_ir_elf_symbol_type(raw.info),

        .visibility =
            ueec_ir_elf_symbol_visibility(raw.other),

        .section_id = section_id,

        .value = raw.value,
        .size = raw.size,

        .source_name_offset = raw.name,
        .source_info = raw.info,
        .source_other = raw.other,
        .source_section_index = raw.section_index
    };

    ueec_ir_symbol *symbol = NULL;

    ueec_ir_status status =
        ueec_ir_symbol_create(
            &desc,
            name.data,
            name.length,
            &symbol
        );

    if (status == UEEC_IR_OK)

        status = ueec_ir_module_add_symbol(
            module, &symbol
        );

    ueec_ir_symbol_destroy(&symbol);

    if (status != UEEC_IR_OK)

        return import_result(
            diagnostic, status,
            UEEC_ELF_OK,
            UEEC_IR_IMPORT_SYMBOL,
            source_table_index,
            source_index
        );

    return UEEC_IR_OK;
}

ueec_ir_status ueec_ir_import_elf_symbols(
    const uint8_t *data,
    size_t size,
    const char *source_name,
    size_t source_name_length,
    ueec_ir_module **result,
    ueec_ir_import_result *diagnostic
)
{
    if (!result || *result)

        return import_result(
            diagnostic,
            UEEC_IR_INVALID_ARGUMENT,
            UEEC_ELF_OK,
            UEEC_IR_IMPORT_INPUT,
            UINT64_MAX, UINT64_MAX
        );

    ueec_ir_module *module = NULL;

    ueec_ir_status status =
        ueec_ir_import_elf_sections(
            data, size,
            source_name,
            source_name_length,
            &module,
            diagnostic
        );

    if (status != UEEC_IR_OK)
        return status;

    size_t section_count =
        ueec_ir_module_section_count(module);

    for (size_t i = 0;
         i < section_count;
         ++i) {

        const ueec_ir_section_desc *section =
            ueec_ir_section_get_desc(
                ueec_ir_module_section_at(
                    module, i
                )
            );

        if (section->source_type != SHT_SYMTAB &&
            section->source_type != SHT_DYNSYM)
            continue;

        uint64_t source_table_index =
            section->source_index;

        ueec_elf_symbol_table table;

        ueec_elf_status elf_status =
            ueec_elf_get_symbol_table(
                data, size,
                source_table_index,
                &table
            );

        if (elf_status != UEEC_ELF_OK) {

            ueec_ir_module_destroy(&module);

            return import_result(
                diagnostic,
                parser_status(elf_status),
                elf_status,
                UEEC_IR_IMPORT_SYMBOL,
                source_table_index,
                UINT64_MAX
            );
        }

        if (table.count >
            UEEC_IR_MAX_SYMBOLS -
            ueec_ir_module_symbol_count(module)) {

            ueec_ir_module_destroy(&module);

            return import_result(
                diagnostic,
                UEEC_IR_LIMIT_EXCEEDED,
                UEEC_ELF_OK,
                UEEC_IR_IMPORT_SYMBOL,
                source_table_index,
                UINT64_MAX
            );
        }

        for (uint64_t j = 0;
             j < table.count;
             ++j) {

            status = import_symbol(
                data, size,
                section->id,
                source_table_index,
                j, module,
                diagnostic
            );

            if (status != UEEC_IR_OK) {

                ueec_ir_module_destroy(&module);

                return status;
            }
        }
    }

    ueec_ir_validation_result validation;

    status = ueec_ir_validate_elf_symbols(
        module, &validation
    );

    if (status != UEEC_IR_OK) {

        ueec_ir_module_destroy(&module);

        import_result(
            diagnostic, status,
            UEEC_ELF_OK,
            UEEC_IR_IMPORT_VALIDATION,
            UINT64_MAX, UINT64_MAX
        );

        if (diagnostic)
            diagnostic->validation = validation;

        return status;
    }

    *result = module;

    return import_result(
        diagnostic,
        UEEC_IR_OK,
        UEEC_ELF_OK,
        UEEC_IR_IMPORT_NONE,
        UINT64_MAX, UINT64_MAX
    );
}

static ueec_ir_status import_relocation(
    const uint8_t *data,
    size_t size,
    uint64_t table_section_id,
    const ueec_elf_relocation_table *table,
    uint64_t source_index,
    ueec_ir_module *module,
    ueec_ir_import_result *diagnostic
)
{
    ueec_elf_relocation raw;

    ueec_elf_status elf_status =
        ueec_elf_parse_relocation(
            data, size,
            table->section_index,
            source_index,
            &raw
        );

    if (elf_status != UEEC_ELF_OK)

        return import_result(
            diagnostic,
            parser_status(elf_status),
            elf_status,
            UEEC_IR_IMPORT_RELOCATION,
            table->section_index,
            source_index
        );

    const ueec_ir_section_desc *target =
        ueec_ir_section_get_desc(
            ueec_ir_module_find_source_section(
                module,
                table->target_section_index
            )
        );

    const ueec_ir_section_desc *symbol_table =
        ueec_ir_section_get_desc(
            ueec_ir_module_find_source_section(
                module,
                table->symbol_table_index
            )
        );

    const ueec_ir_symbol_desc *symbol =
        ueec_ir_symbol_get_desc(
            ueec_ir_module_find_source_symbol(
                module,
                table->symbol_table_index,
                raw.symbol_index
            )
        );

    if (!target || !symbol_table || !symbol)

        return import_result(
            diagnostic,
            UEEC_IR_INVALID_RELOCATION_REFERENCE,
            UEEC_ELF_OK,
            UEEC_IR_IMPORT_RELOCATION,
            table->section_index,
            source_index
        );

    const ueec_ir_source *source =
        ueec_ir_module_source(module);

    const ueec_ir_relocation_desc desc = {
        .id =
            (uint64_t)
            ueec_ir_module_relocation_count(module)
            + 1,

        .table_section_id = table_section_id,
        .source_table_index = table->section_index,
        .source_index = source_index,

        .target_section_id = target->id,
        .source_target_section_index =
            table->target_section_index,

        .symbol_table_section_id = symbol_table->id,
        .source_symbol_table_index =
            table->symbol_table_index,

        .symbol_id = symbol->id,
        .source_symbol_index = raw.symbol_index,

        .offset = raw.offset,

        .source_namespace = {
            .format = source->format,
            .machine = source->elf.machine,
            .object_class = source->elf.elf_class,
            .encoding = source->elf.encoding
        },

        .type = raw.type,

        .field_size = 0,

        .addend_kind = raw.has_addend
            ? UEEC_IR_RELOC_ADDEND_EXPLICIT
            : UEEC_IR_RELOC_ADDEND_IMPLICIT,

        .addend =
            raw.has_addend ? raw.addend : 0,

        .source_info = raw.info
    };

    ueec_ir_relocation *relocation = NULL;

    ueec_ir_status status =
        ueec_ir_relocation_create(
            &desc, &relocation
        );

    if (status == UEEC_IR_OK)

        status = ueec_ir_module_add_relocation(
            module, &relocation
        );

    ueec_ir_relocation_destroy(&relocation);

    if (status != UEEC_IR_OK)

        return import_result(
            diagnostic,
            status,
            UEEC_ELF_OK,
            UEEC_IR_IMPORT_RELOCATION,
            table->section_index,
            source_index
        );

    return UEEC_IR_OK;
}

ueec_ir_status ueec_ir_import_elf_module(
    const uint8_t *data,
    size_t size,
    const char *source_name,
    size_t source_name_length,
    ueec_ir_module **result,
    ueec_ir_import_result *diagnostic
)
{
    if (!result || *result)

        return import_result(
            diagnostic,
            UEEC_IR_INVALID_ARGUMENT,
            UEEC_ELF_OK,
            UEEC_IR_IMPORT_INPUT,
            UINT64_MAX, UINT64_MAX
        );

    ueec_ir_module *module = NULL;

    ueec_ir_status status =
        ueec_ir_import_elf_symbols(
            data, size,
            source_name,
            source_name_length,
            &module,
            diagnostic
        );

    if (status != UEEC_IR_OK)
        return status;

    size_t section_count =
        ueec_ir_module_section_count(module);

    for (size_t i = 0;
         i < section_count;
         ++i) {

        const ueec_ir_section_desc *section =
            ueec_ir_section_get_desc(
                ueec_ir_module_section_at(
                    module, i
                )
            );

        uint64_t source_table_index =
            section->source_index;

#ifdef SHT_RELR
        if (section->source_type == SHT_RELR) {

            ueec_ir_module_destroy(&module);

            return import_result(
                diagnostic,
                UEEC_IR_UNSUPPORTED_SOURCE,
                UEEC_ELF_OK,
                UEEC_IR_IMPORT_RELOCATION,
                source_table_index,
                UINT64_MAX
            );
        }
#endif

        if (section->source_type != SHT_REL &&
            section->source_type != SHT_RELA)
            continue;

        ueec_elf_relocation_table table;

        ueec_elf_status elf_status =
            ueec_elf_get_relocation_table(
                data, size,
                source_table_index,
                &table
            );

        if (elf_status != UEEC_ELF_OK) {

            ueec_ir_module_destroy(&module);

            return import_result(
                diagnostic,
                parser_status(elf_status),
                elf_status,
                UEEC_IR_IMPORT_RELOCATION,
                source_table_index,
                UINT64_MAX
            );
        }

        if (table.count >
            UEEC_IR_MAX_RELOCATIONS -
            ueec_ir_module_relocation_count(module)) {

            ueec_ir_module_destroy(&module);

            return import_result(
                diagnostic,
                UEEC_IR_LIMIT_EXCEEDED,
                UEEC_ELF_OK,
                UEEC_IR_IMPORT_RELOCATION,
                source_table_index,
                UINT64_MAX
            );
        }

        for (uint64_t j = 0;
             j < table.count;
             ++j) {

            status = import_relocation(
                data, size,
                section->id,
                &table,
                j, module,
                diagnostic
            );

            if (status != UEEC_IR_OK) {

                ueec_ir_module_destroy(&module);

                return status;
            }
        }
    }

    ueec_ir_validation_result validation;

    status = ueec_ir_validate_elf_module(
        module, &validation
    );

    if (status != UEEC_IR_OK) {

        ueec_ir_module_destroy(&module);

        import_result(
            diagnostic,
            status,
            UEEC_ELF_OK,
            UEEC_IR_IMPORT_VALIDATION,
            UINT64_MAX, UINT64_MAX
        );

        if (diagnostic)
            diagnostic->validation = validation;

        return status;
    }

    *result = module;

    return import_result(
        diagnostic,
        UEEC_IR_OK,
        UEEC_ELF_OK,
        UEEC_IR_IMPORT_NONE,
        UINT64_MAX, UINT64_MAX
    );
}

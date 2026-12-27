#include "ir_validate.h"

#include <stdbool.h>

static ueec_ir_status validation_result(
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

static bool valid_name(
    ueec_ir_name_view name,
    size_t limit
)
{
    if (name.length > limit)
        return false;

    if (!name.data)
        return name.length == 0;

    return name.data[name.length] == '\0';
}

static bool valid_alignment(uint64_t alignment)
{
    return alignment == 0 ||
        (alignment & (alignment - 1)) == 0;
}

static bool valid_payload(
    const ueec_ir_payload_view *view
)
{
    switch (view->kind) {

    case UEEC_IR_PAYLOAD_NONE:

        return view->data == NULL &&
               view->file_size == 0 &&
               view->logical_size == 0;

    case UEEC_IR_PAYLOAD_FILE:

        return view->file_size <=
                   UEEC_IR_MAX_PAYLOAD_SIZE &&
               view->logical_size ==
                   (uint64_t)view->file_size &&
               (view->file_size
                   ? view->data != NULL
                   : view->data == NULL);

    case UEEC_IR_PAYLOAD_ZERO_FILL:

        return view->data == NULL &&
               view->file_size == 0;

    default:
        return false;
    }
}

static bool compatible_payload(
    ueec_ir_section_kind section_kind,
    ueec_ir_payload_kind payload_kind
)
{
    switch (section_kind) {

    case UEEC_IR_SECTION_OTHER:
        return true;

    case UEEC_IR_SECTION_INACTIVE:
        return payload_kind ==
               UEEC_IR_PAYLOAD_NONE;

    case UEEC_IR_SECTION_CODE:
    case UEEC_IR_SECTION_RODATA:
    case UEEC_IR_SECTION_DATA:
    case UEEC_IR_SECTION_METADATA:

        return payload_kind ==
               UEEC_IR_PAYLOAD_FILE;

    case UEEC_IR_SECTION_BSS:

        return payload_kind ==
               UEEC_IR_PAYLOAD_ZERO_FILL;

    default:
        return false;
    }
}

static ueec_ir_status validate_section(
    const ueec_ir_module *module,
    size_t index,
    ueec_ir_payload_view *payload,
    ueec_ir_validation_result *result
)
{
    const ueec_ir_section *section =
        ueec_ir_module_section_at(
            module, index
        );

    const ueec_ir_section_desc *desc =
        ueec_ir_section_get_desc(section);

    if (!desc || desc->id == 0)

        return validation_result(
            result,
            UEEC_IR_INVALID_SECTION,
            UEEC_IR_VALIDATION_SECTION,
            index, 0
        );

    const uint32_t allowed_attributes =
        UEEC_IR_SECTION_ALLOC |
        UEEC_IR_SECTION_WRITE |
        UEEC_IR_SECTION_EXEC |
        UEEC_IR_SECTION_TLS;

    if ((unsigned)desc->kind >
            UEEC_IR_SECTION_METADATA ||
        !valid_alignment(desc->alignment) ||
        (desc->attributes & ~allowed_attributes) ||
        (desc->kind == UEEC_IR_SECTION_INACTIVE &&
         desc->attributes != 0) ||
        !valid_name(
            ueec_ir_section_get_name(section),
            UEEC_IR_MAX_SECTION_NAME
        ))

        return validation_result(
            result,
            UEEC_IR_INVALID_SECTION,
            UEEC_IR_VALIDATION_SECTION,
            index, desc->id
        );

    if (ueec_ir_module_find_section(
            module, desc->id
        ) != section ||
        ueec_ir_module_find_source_section(
            module, desc->source_index
        ) != section)

        return validation_result(
            result,
            UEEC_IR_DUPLICATE_SECTION,
            UEEC_IR_VALIDATION_SECTION,
            index, desc->id
        );

    ueec_ir_status status =
        ueec_ir_payload_get(
            ueec_ir_section_get_payload(section),
            payload
        );

    if (status != UEEC_IR_OK ||
        !valid_payload(payload))

        return validation_result(
            result,
            UEEC_IR_INVALID_PAYLOAD,
            UEEC_IR_VALIDATION_SECTION,
            index, desc->id
        );

    if (!compatible_payload(
            desc->kind, payload->kind
        ))

        return validation_result(
            result,
            UEEC_IR_INVALID_SECTION,
            UEEC_IR_VALIDATION_SECTION,
            index, desc->id
        );

    return UEEC_IR_OK;
}

ueec_ir_status ueec_ir_validate_module_sections(
    const ueec_ir_module *module,
    ueec_ir_validation_result *result
)
{
    if (!module)

        return validation_result(
            result,
            UEEC_IR_INVALID_ARGUMENT,
            UEEC_IR_VALIDATION_MODULE,
            SIZE_MAX, 0
        );

    ueec_ir_status status =
        ueec_ir_source_validate(
            ueec_ir_module_source(module),
            ueec_ir_module_target(module)
        );

    if (status != UEEC_IR_OK)

        return validation_result(
            result, status,
            UEEC_IR_VALIDATION_MODULE,
            SIZE_MAX, 0
        );

    if (!valid_name(
            ueec_ir_module_source_name(module),
            UEEC_IR_MAX_SOURCE_NAME
        ))

        return validation_result(
            result,
            UEEC_IR_INVALID_MODULE,
            UEEC_IR_VALIDATION_MODULE,
            SIZE_MAX, 0
        );

    size_t count =
        ueec_ir_module_section_count(module);

    if (count > UEEC_IR_MAX_SECTIONS)

        return validation_result(
            result,
            UEEC_IR_LIMIT_EXCEEDED,
            UEEC_IR_VALIDATION_MODULE,
            SIZE_MAX, 0
        );

    size_t file_bytes = 0;
    uint64_t logical_bytes = 0;

    for (size_t i = 0; i < count; ++i) {

        ueec_ir_payload_view payload;

        status = validate_section(
            module, i, &payload, result
        );

        if (status != UEEC_IR_OK)
            return status;

        const ueec_ir_section_desc *desc =
            ueec_ir_section_get_desc(
                ueec_ir_module_section_at(
                    module, i
                )
            );

        if (payload.file_size >
            UEEC_IR_MAX_MODULE_FILE_BYTES -
            file_bytes)

            return validation_result(
                result,
                UEEC_IR_LIMIT_EXCEEDED,
                UEEC_IR_VALIDATION_SECTION,
                i, desc->id
            );

        if (payload.logical_size >
            UINT64_MAX - logical_bytes)

            return validation_result(
                result,
                UEEC_IR_OVERFLOW,
                UEEC_IR_VALIDATION_SECTION,
                i, desc->id
            );

        file_bytes += payload.file_size;
        logical_bytes += payload.logical_size;
    }

    if (file_bytes !=
            ueec_ir_module_section_file_bytes(module) ||
        logical_bytes !=
            ueec_ir_module_section_logical_bytes(module))

        return validation_result(
            result,
            UEEC_IR_INVALID_MODULE,
            UEEC_IR_VALIDATION_MODULE,
            SIZE_MAX, 0
        );

    return validation_result(
        result,
        UEEC_IR_OK,
        UEEC_IR_VALIDATION_NONE,
        SIZE_MAX, 0
    );
}

static ueec_ir_status validate_symbol(
    const ueec_ir_module *module,
    const ueec_ir_symbol *symbol
)
{
    const ueec_ir_symbol_desc *desc =
        ueec_ir_symbol_get_desc(symbol);

    if (!desc ||
        desc->id == 0 ||
        desc->table_section_id == 0)
        return UEEC_IR_INVALID_SYMBOL;

    if ((unsigned)desc->state >
            UEEC_IR_SYMBOL_COMMON ||
        (unsigned)desc->binding >
            UEEC_IR_SYMBOL_BIND_UNIQUE ||
        (unsigned)desc->type >
            UEEC_IR_SYMBOL_TYPE_IFUNC ||
        (unsigned)desc->visibility >
            UEEC_IR_SYMBOL_VIS_PROTECTED)
        return UEEC_IR_INVALID_SYMBOL;

    if (!valid_name(
            ueec_ir_symbol_get_name(symbol),
            UEEC_IR_MAX_SYMBOL_NAME
        ))
        return UEEC_IR_INVALID_SYMBOL;

    if ((desc->state ==
            UEEC_IR_SYMBOL_SECTION_RELATIVE) !=
        (desc->section_id != 0))
        return UEEC_IR_INVALID_SYMBOL;

    if (ueec_ir_module_find_symbol(
            module, desc->id
        ) != symbol ||
        ueec_ir_module_find_source_symbol(
            module,
            desc->source_table_index,
            desc->source_index
        ) != symbol)
        return UEEC_IR_DUPLICATE_SYMBOL;

    const ueec_ir_section_desc *table =
        ueec_ir_section_get_desc(
            ueec_ir_module_find_section(
                module, desc->table_section_id
            )
        );

    if (!table ||
        table->kind != UEEC_IR_SECTION_METADATA ||
        table->source_index != desc->source_table_index)
        return UEEC_IR_INVALID_SYMBOL_REFERENCE;

    if (desc->state ==
        UEEC_IR_SYMBOL_SECTION_RELATIVE) {

        const ueec_ir_section_desc *section =
            ueec_ir_section_get_desc(
                ueec_ir_module_find_section(
                    module, desc->section_id
                )
            );

        if (!section ||
            section->kind == UEEC_IR_SECTION_INACTIVE ||
            section->source_index !=
                desc->source_section_index)
            return UEEC_IR_INVALID_SYMBOL_REFERENCE;
    }

    return UEEC_IR_OK;
}

static ueec_ir_status validate_relocation(
    const ueec_ir_module *module,
    const ueec_ir_relocation *relocation
)
{
    const ueec_ir_relocation_desc *desc =
        ueec_ir_relocation_get_desc(relocation);

    if (!desc ||
        desc->id == 0 ||
        desc->table_section_id == 0 ||
        desc->target_section_id == 0 ||
        desc->symbol_table_section_id == 0 ||
        desc->symbol_id == 0)
        return UEEC_IR_INVALID_RELOCATION;

    const ueec_ir_source *source =
        ueec_ir_module_source(module);

    if (desc->source_namespace.format != source->format ||
        desc->source_namespace.machine !=
            source->elf.machine ||
        desc->source_namespace.object_class !=
            source->elf.elf_class ||
        desc->source_namespace.encoding !=
            source->elf.encoding)
        return UEEC_IR_INVALID_RELOCATION;

    switch (desc->addend_kind) {

    case UEEC_IR_RELOC_ADDEND_IMPLICIT:

        if (desc->addend != 0)
            return UEEC_IR_INVALID_RELOCATION;

        break;

    case UEEC_IR_RELOC_ADDEND_EXPLICIT:
        break;

    default:
        return UEEC_IR_INVALID_RELOCATION;
    }

    if (desc->field_size != 0 &&
        desc->field_size - 1 >
            UINT64_MAX - desc->offset)
        return UEEC_IR_OVERFLOW;

    if (ueec_ir_module_find_relocation(
            module, desc->id
        ) != relocation ||
        ueec_ir_module_find_source_relocation(
            module,
            desc->source_table_index,
            desc->source_index
        ) != relocation)
        return UEEC_IR_DUPLICATE_RELOCATION;

    const ueec_ir_section_desc *table =
        ueec_ir_section_get_desc(
            ueec_ir_module_find_section(
                module, desc->table_section_id
            )
        );

    if (!table ||
        table->kind != UEEC_IR_SECTION_METADATA ||
        table->source_index != desc->source_table_index ||
        table->source_link !=
            desc->source_symbol_table_index ||
        table->source_info !=
            desc->source_target_section_index)
        return UEEC_IR_INVALID_RELOCATION_REFERENCE;

    const ueec_ir_section *target =
        ueec_ir_module_find_section(
            module, desc->target_section_id
        );

    const ueec_ir_section_desc *target_desc =
        ueec_ir_section_get_desc(target);

    if (!target_desc ||
        target_desc->kind == UEEC_IR_SECTION_INACTIVE ||
        target_desc->source_index !=
            desc->source_target_section_index)
        return UEEC_IR_INVALID_RELOCATION_REFERENCE;

    const ueec_ir_section_desc *symbol_table =
        ueec_ir_section_get_desc(
            ueec_ir_module_find_section(
                module,
                desc->symbol_table_section_id
            )
        );

    if (!symbol_table ||
        symbol_table->kind != UEEC_IR_SECTION_METADATA ||
        symbol_table->source_index !=
            desc->source_symbol_table_index)
        return UEEC_IR_INVALID_RELOCATION_REFERENCE;

    const ueec_ir_symbol_desc *symbol =
        ueec_ir_symbol_get_desc(
            ueec_ir_module_find_symbol(
                module, desc->symbol_id
            )
        );

    if (!symbol ||
        symbol->table_section_id !=
            desc->symbol_table_section_id ||
        symbol->source_table_index !=
            desc->source_symbol_table_index ||
        symbol->source_index !=
            desc->source_symbol_index)
        return UEEC_IR_INVALID_RELOCATION_REFERENCE;

    ueec_ir_payload_view payload;

    ueec_ir_status status =
        ueec_ir_payload_get(
            ueec_ir_section_get_payload(target),
            &payload
        );

    if (status != UEEC_IR_OK)
        return status;

    if (desc->offset > payload.logical_size)
        return UEEC_IR_INVALID_RELOCATION_RANGE;

    if (desc->field_size != 0 &&
        desc->field_size >
            payload.logical_size - desc->offset)
        return UEEC_IR_INVALID_RELOCATION_RANGE;

    return UEEC_IR_OK;
}

ueec_ir_status ueec_ir_validate_module(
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

    size_t symbol_count =
        ueec_ir_module_symbol_count(module);

    size_t relocation_count =
        ueec_ir_module_relocation_count(module);

    if (symbol_count > UEEC_IR_MAX_SYMBOLS ||
        relocation_count > UEEC_IR_MAX_RELOCATIONS)

        return validation_result(
            result,
            UEEC_IR_LIMIT_EXCEEDED,
            UEEC_IR_VALIDATION_MODULE,
            SIZE_MAX, 0
        );

    size_t symbol_name_bytes = 0;

    for (size_t i = 0;
         i < symbol_count;
         ++i) {

        const ueec_ir_symbol *symbol =
            ueec_ir_module_symbol_at(
                module, i
            );

        const ueec_ir_symbol_desc *desc =
            ueec_ir_symbol_get_desc(symbol);

        status = validate_symbol(module, symbol);

        if (status != UEEC_IR_OK)

            return validation_result(
                result, status,
                UEEC_IR_VALIDATION_SYMBOL,
                i, desc ? desc->id : 0
            );

        ueec_ir_name_view name =
            ueec_ir_symbol_get_name(symbol);

        size_t bytes =
            name.data ? name.length + 1 : 0;

        if (bytes >
            UEEC_IR_MAX_MODULE_SYMBOL_NAME_BYTES -
            symbol_name_bytes)

            return validation_result(
                result,
                UEEC_IR_LIMIT_EXCEEDED,
                UEEC_IR_VALIDATION_SYMBOL,
                i, desc->id
            );

        symbol_name_bytes += bytes;
    }

    if (symbol_name_bytes !=
        ueec_ir_module_symbol_name_bytes(module))

        return validation_result(
            result,
            UEEC_IR_INVALID_MODULE,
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

        status = validate_relocation(
            module, relocation
        );

        if (status != UEEC_IR_OK)

            return validation_result(
                result, status,
                UEEC_IR_VALIDATION_RELOCATION,
                i, desc ? desc->id : 0
            );
    }

    return validation_result(
        result,
        UEEC_IR_OK,
        UEEC_IR_VALIDATION_NONE,
        SIZE_MAX, 0
    );
}

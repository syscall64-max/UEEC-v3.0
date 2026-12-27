#include "ir_module.h"

#include <stdlib.h>
#include <string.h>

struct ueec_ir_module {

    ueec_ir_target target;
    ueec_ir_source source;

    char *source_name;
    size_t source_name_length;

    ueec_ir_section **sections;

    size_t section_count;
    size_t section_capacity;

    size_t section_file_bytes;
    uint64_t section_logical_bytes;

    ueec_ir_symbol **symbols;

    size_t symbol_count;
    size_t symbol_capacity;
    size_t symbol_name_bytes;

    ueec_ir_relocation **relocations;

    size_t relocation_count;
    size_t relocation_capacity;

};

ueec_ir_status ueec_ir_module_create(
    const ueec_ir_target *target,
    const ueec_ir_source *source,
    const char *source_name,
    size_t source_name_length,
    ueec_ir_module **result
)
{
    if (!target || !source || !result ||
        *result != NULL)
        return UEEC_IR_INVALID_ARGUMENT;

    if (!source_name && source_name_length != 0)
        return UEEC_IR_INVALID_ARGUMENT;

    if (source_name_length == SIZE_MAX)
        return UEEC_IR_OVERFLOW;

    if (source_name_length > UEEC_IR_MAX_SOURCE_NAME)
        return UEEC_IR_LIMIT_EXCEEDED;

    ueec_ir_status status =
        ueec_ir_source_validate(source, target);

    if (status != UEEC_IR_OK)
        return status;

    ueec_ir_module *module =
        calloc(1, sizeof(*module));

    if (!module)
        return UEEC_IR_OUT_OF_MEMORY;

    module->target = *target;
    module->source = *source;

    if (source_name) {

        module->source_name =
            malloc(source_name_length + 1);

        if (!module->source_name) {
            free(module);
            return UEEC_IR_OUT_OF_MEMORY;
        }

        memcpy(
            module->source_name,
            source_name,
            source_name_length
        );

        module->source_name[source_name_length] =
            '\0';

        module->source_name_length =
            source_name_length;
    }

    *result = module;

    return UEEC_IR_OK;
}

void ueec_ir_module_destroy(
    ueec_ir_module **module
)
{
    if (!module || !*module)
        return;

    for (size_t i = 0;
         i < (*module)->relocation_count;
         ++i) {

        ueec_ir_relocation_destroy(
            &(*module)->relocations[i]
        );
    }

    free((*module)->relocations);

    for (size_t i = 0;
         i < (*module)->symbol_count;
         ++i) {

        ueec_ir_symbol_destroy(
            &(*module)->symbols[i]
        );
    }

    free((*module)->symbols);

    for (size_t i = 0;
         i < (*module)->section_count;
         ++i) {

        ueec_ir_section_destroy(
            &(*module)->sections[i]
        );
    }

    free((*module)->sections);

    free((*module)->source_name);

    free(*module);

    *module = NULL;
}

const ueec_ir_target *ueec_ir_module_target(
    const ueec_ir_module *module
)
{
    return module ? &module->target : NULL;
}

const ueec_ir_source *ueec_ir_module_source(
    const ueec_ir_module *module
)
{
    return module ? &module->source : NULL;
}

ueec_ir_name_view ueec_ir_module_source_name(
    const ueec_ir_module *module
)
{
    if (!module)
        return (ueec_ir_name_view){0};

    return (ueec_ir_name_view){
        .data = module->source_name,
        .length = module->source_name_length
    };
}

size_t ueec_ir_module_section_count(
    const ueec_ir_module *module
)
{
    return module ? module->section_count : 0;
}

const ueec_ir_section *ueec_ir_module_section_at(
    const ueec_ir_module *module,
    size_t index
)
{
    if (!module || index >= module->section_count)
        return NULL;

    return module->sections[index];
}

const ueec_ir_section *ueec_ir_module_find_section(
    const ueec_ir_module *module,
    uint64_t id
)
{
    if (!module || id == 0)
        return NULL;

    for (size_t i = 0;
         i < module->section_count;
         ++i) {

        const ueec_ir_section_desc *desc =
            ueec_ir_section_get_desc(
                module->sections[i]
            );

        if (desc->id == id)
            return module->sections[i];
    }

    return NULL;
}

const ueec_ir_section *
ueec_ir_module_find_source_section(
    const ueec_ir_module *module,
    uint64_t source_index
)
{
    if (!module)
        return NULL;

    for (size_t i = 0;
         i < module->section_count;
         ++i) {

        const ueec_ir_section_desc *desc =
            ueec_ir_section_get_desc(
                module->sections[i]
            );

        if (desc->source_index == source_index)
            return module->sections[i];
    }

    return NULL;
}

size_t ueec_ir_module_section_file_bytes(
    const ueec_ir_module *module
)
{
    return module ? module->section_file_bytes : 0;
}

uint64_t ueec_ir_module_section_logical_bytes(
    const ueec_ir_module *module
)
{
    return module ? module->section_logical_bytes : 0;
}

ueec_ir_status ueec_ir_module_add_section(
    ueec_ir_module *module,
    ueec_ir_section **section
)
{
    if (!module || !section || !*section)
        return UEEC_IR_INVALID_ARGUMENT;

    const ueec_ir_section_desc *desc =
        ueec_ir_section_get_desc(*section);

    if (!desc || desc->id == 0)
        return UEEC_IR_INVALID_SECTION;

    if (ueec_ir_module_find_section(
            module, desc->id
        ) ||
        ueec_ir_module_find_source_section(
            module, desc->source_index
        ))
        return UEEC_IR_DUPLICATE_SECTION;

    if (module->section_count >=
        UEEC_IR_MAX_SECTIONS)
        return UEEC_IR_LIMIT_EXCEEDED;

    ueec_ir_payload_view view;

    ueec_ir_status status = ueec_ir_payload_get(
        ueec_ir_section_get_payload(*section),
        &view
    );

    if (status != UEEC_IR_OK)
        return status;

    if (view.file_size >
        UEEC_IR_MAX_MODULE_FILE_BYTES -
        module->section_file_bytes)
        return UEEC_IR_LIMIT_EXCEEDED;

    if (view.logical_size >
        UINT64_MAX - module->section_logical_bytes)
        return UEEC_IR_OVERFLOW;

    if (module->section_count ==
        module->section_capacity) {

        size_t capacity =
            module->section_capacity
            ? module->section_capacity * 2
            : 4;

        if (capacity > UEEC_IR_MAX_SECTIONS)
            capacity = UEEC_IR_MAX_SECTIONS;

        if (capacity >
            SIZE_MAX / sizeof(*module->sections))
            return UEEC_IR_OVERFLOW;

        ueec_ir_section **sections = realloc(
            module->sections,
            capacity * sizeof(*module->sections)
        );

        if (!sections)
            return UEEC_IR_OUT_OF_MEMORY;

        module->sections = sections;
        module->section_capacity = capacity;
    }

    module->sections[module->section_count] =
        *section;

    ++module->section_count;

    module->section_file_bytes += view.file_size;

    module->section_logical_bytes +=
        view.logical_size;

    *section = NULL;

    return UEEC_IR_OK;
}

size_t ueec_ir_module_symbol_count(
    const ueec_ir_module *module
)
{
    return module ? module->symbol_count : 0;
}

const ueec_ir_symbol *ueec_ir_module_symbol_at(
    const ueec_ir_module *module,
    size_t index
)
{
    if (!module || index >= module->symbol_count)
        return NULL;

    return module->symbols[index];
}

const ueec_ir_symbol *ueec_ir_module_find_symbol(
    const ueec_ir_module *module,
    uint64_t id
)
{
    if (!module || id == 0)
        return NULL;

    for (size_t i = 0;
         i < module->symbol_count;
         ++i) {

        const ueec_ir_symbol_desc *desc =
            ueec_ir_symbol_get_desc(
                module->symbols[i]
            );

        if (desc->id == id)
            return module->symbols[i];
    }

    return NULL;
}

const ueec_ir_symbol *
ueec_ir_module_find_source_symbol(
    const ueec_ir_module *module,
    uint64_t source_table_index,
    uint64_t source_index
)
{
    if (!module)
        return NULL;

    for (size_t i = 0;
         i < module->symbol_count;
         ++i) {

        const ueec_ir_symbol_desc *desc =
            ueec_ir_symbol_get_desc(
                module->symbols[i]
            );

        if (desc->source_table_index ==
                source_table_index &&
            desc->source_index == source_index)
            return module->symbols[i];
    }

    return NULL;
}

size_t ueec_ir_module_symbol_name_bytes(
    const ueec_ir_module *module
)
{
    return module ? module->symbol_name_bytes : 0;
}

ueec_ir_status ueec_ir_module_add_symbol(
    ueec_ir_module *module,
    ueec_ir_symbol **symbol
)
{
    if (!module || !symbol || !*symbol)
        return UEEC_IR_INVALID_ARGUMENT;

    const ueec_ir_symbol_desc *desc =
        ueec_ir_symbol_get_desc(*symbol);

    if (!desc || desc->id == 0)
        return UEEC_IR_INVALID_SYMBOL;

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

        const ueec_ir_section_desc *target =
            ueec_ir_section_get_desc(
                ueec_ir_module_find_section(
                    module, desc->section_id
                )
            );

        if (!target ||
            target->kind == UEEC_IR_SECTION_INACTIVE ||
            target->source_index !=
                desc->source_section_index)
            return UEEC_IR_INVALID_SYMBOL_REFERENCE;
    }

    for (size_t i = 0;
         i < module->symbol_count;
         ++i) {

        const ueec_ir_symbol_desc *existing =
            ueec_ir_symbol_get_desc(
                module->symbols[i]
            );

        if (existing->id == desc->id ||
            (existing->source_table_index ==
                desc->source_table_index &&
             existing->source_index ==
                desc->source_index))
            return UEEC_IR_DUPLICATE_SYMBOL;
    }

    if (module->symbol_count >= UEEC_IR_MAX_SYMBOLS)
        return UEEC_IR_LIMIT_EXCEEDED;

    ueec_ir_name_view name =
        ueec_ir_symbol_get_name(*symbol);

    size_t name_bytes =
        name.data ? name.length + 1 : 0;

    if (name_bytes >
        UEEC_IR_MAX_MODULE_SYMBOL_NAME_BYTES -
        module->symbol_name_bytes)
        return UEEC_IR_LIMIT_EXCEEDED;

    if (module->symbol_count ==
        module->symbol_capacity) {

        size_t capacity =
            module->symbol_capacity
            ? module->symbol_capacity * 2
            : 4;

        if (capacity > UEEC_IR_MAX_SYMBOLS)
            capacity = UEEC_IR_MAX_SYMBOLS;

        if (capacity >
            SIZE_MAX / sizeof(*module->symbols))
            return UEEC_IR_OVERFLOW;

        ueec_ir_symbol **symbols = realloc(
            module->symbols,
            capacity * sizeof(*module->symbols)
        );

        if (!symbols)
            return UEEC_IR_OUT_OF_MEMORY;

        module->symbols = symbols;
        module->symbol_capacity = capacity;
    }

    module->symbols[module->symbol_count] =
        *symbol;

    ++module->symbol_count;

    module->symbol_name_bytes += name_bytes;

    *symbol = NULL;

    return UEEC_IR_OK;
}

size_t ueec_ir_module_relocation_count(
    const ueec_ir_module *module
)
{
    return module ? module->relocation_count : 0;
}

const ueec_ir_relocation *
ueec_ir_module_relocation_at(
    const ueec_ir_module *module,
    size_t index
)
{
    if (!module ||
        index >= module->relocation_count)
        return NULL;

    return module->relocations[index];
}

const ueec_ir_relocation *
ueec_ir_module_find_relocation(
    const ueec_ir_module *module,
    uint64_t id
)
{
    if (!module || id == 0)
        return NULL;

    for (size_t i = 0;
         i < module->relocation_count;
         ++i) {

        const ueec_ir_relocation_desc *desc =
            ueec_ir_relocation_get_desc(
                module->relocations[i]
            );

        if (desc->id == id)
            return module->relocations[i];
    }

    return NULL;
}

const ueec_ir_relocation *
ueec_ir_module_find_source_relocation(
    const ueec_ir_module *module,
    uint64_t source_table_index,
    uint64_t source_index
)
{
    if (!module)
        return NULL;

    for (size_t i = 0;
         i < module->relocation_count;
         ++i) {

        const ueec_ir_relocation_desc *desc =
            ueec_ir_relocation_get_desc(
                module->relocations[i]
            );

        if (desc->source_table_index ==
                source_table_index &&
            desc->source_index == source_index)
            return module->relocations[i];
    }

    return NULL;
}

ueec_ir_status ueec_ir_module_add_relocation(
    ueec_ir_module *module,
    ueec_ir_relocation **relocation
)
{
    if (!module || !relocation || !*relocation)
        return UEEC_IR_INVALID_ARGUMENT;

    const ueec_ir_relocation_desc *desc =
        ueec_ir_relocation_get_desc(*relocation);

    if (!desc || desc->id == 0)
        return UEEC_IR_INVALID_RELOCATION;

    if (desc->source_namespace.format !=
            module->source.format ||
        desc->source_namespace.machine !=
            module->source.elf.machine ||
        desc->source_namespace.object_class !=
            module->source.elf.elf_class ||
        desc->source_namespace.encoding !=
            module->source.elf.encoding)
        return UEEC_IR_INVALID_RELOCATION;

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

    const ueec_ir_section *target_section =
        ueec_ir_module_find_section(
            module, desc->target_section_id
        );

    const ueec_ir_section_desc *target =
        ueec_ir_section_get_desc(target_section);

    if (!target ||
        target->kind == UEEC_IR_SECTION_INACTIVE ||
        target->source_index !=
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
            ueec_ir_section_get_payload(target_section),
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

    for (size_t i = 0;
         i < module->relocation_count;
         ++i) {

        const ueec_ir_relocation_desc *existing =
            ueec_ir_relocation_get_desc(
                module->relocations[i]
            );

        if (existing->id == desc->id ||
            (existing->source_table_index ==
                desc->source_table_index &&
             existing->source_index ==
                desc->source_index))
            return UEEC_IR_DUPLICATE_RELOCATION;
    }

    if (module->relocation_count >=
        UEEC_IR_MAX_RELOCATIONS)
        return UEEC_IR_LIMIT_EXCEEDED;

    if (module->relocation_count ==
        module->relocation_capacity) {

        size_t capacity =
            module->relocation_capacity
            ? module->relocation_capacity * 2
            : 4;

        if (capacity > UEEC_IR_MAX_RELOCATIONS)
            capacity = UEEC_IR_MAX_RELOCATIONS;

        if (capacity >
            SIZE_MAX / sizeof(*module->relocations))
            return UEEC_IR_OVERFLOW;

        ueec_ir_relocation **items = realloc(
            module->relocations,
            capacity * sizeof(*module->relocations)
        );

        if (!items)
            return UEEC_IR_OUT_OF_MEMORY;

        module->relocations = items;
        module->relocation_capacity = capacity;
    }

    module->relocations[module->relocation_count] =
        *relocation;

    ++module->relocation_count;

    *relocation = NULL;

    return UEEC_IR_OK;
}

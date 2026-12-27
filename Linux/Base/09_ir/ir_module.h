#ifndef UEEC_IR_MODULE_H
#define UEEC_IR_MODULE_H

#include "ir_source.h"
#include "ir_name.h"
#include "ir_section.h"
#include "ir_symbol.h"
#include "ir_relocation.h"

#include <stddef.h>

#define UEEC_IR_MAX_SOURCE_NAME 4096u
#define UEEC_IR_MAX_SECTIONS 4096u
#define UEEC_IR_MAX_SYMBOLS 16384u
#define UEEC_IR_MAX_RELOCATIONS 16384u
#define UEEC_IR_MAX_MODULE_SYMBOL_NAME_BYTES (16u * 1024u * 1024u)
#define UEEC_IR_MAX_MODULE_FILE_BYTES (128u * 1024u * 1024u)

typedef struct ueec_ir_module ueec_ir_module;


/*
 * The output slot must contain NULL.
 * On failure, the output slot is unchanged.
 * A NULL name with length zero means absent.
 */
ueec_ir_status ueec_ir_module_create(
    const ueec_ir_target *target,
    const ueec_ir_source *source,
    const char *source_name,
    size_t source_name_length,
    ueec_ir_module **result
);

void ueec_ir_module_destroy(
    ueec_ir_module **module
);

const ueec_ir_target *ueec_ir_module_target(
    const ueec_ir_module *module
);

const ueec_ir_source *ueec_ir_module_source(
    const ueec_ir_module *module
);

ueec_ir_name_view ueec_ir_module_source_name(
    const ueec_ir_module *module
);


/*
 * Transfers section ownership on success.
 * On failure, the section and module remain unchanged.
 */
ueec_ir_status ueec_ir_module_add_section(
    ueec_ir_module *module,
    ueec_ir_section **section
);

size_t ueec_ir_module_section_count(
    const ueec_ir_module *module
);

const ueec_ir_section *ueec_ir_module_section_at(
    const ueec_ir_module *module,
    size_t index
);

const ueec_ir_section *ueec_ir_module_find_section(
    const ueec_ir_module *module,
    uint64_t id
);

const ueec_ir_section *
ueec_ir_module_find_source_section(
    const ueec_ir_module *module,
    uint64_t source_index
);

size_t ueec_ir_module_section_file_bytes(
    const ueec_ir_module *module
);

uint64_t ueec_ir_module_section_logical_bytes(
    const ueec_ir_module *module
);


/*
 * Transfers symbol ownership on success.
 * On failure, the symbol and module remain unchanged.
 */
ueec_ir_status ueec_ir_module_add_symbol(
    ueec_ir_module *module,
    ueec_ir_symbol **symbol
);

size_t ueec_ir_module_symbol_count(
    const ueec_ir_module *module
);

const ueec_ir_symbol *ueec_ir_module_symbol_at(
    const ueec_ir_module *module,
    size_t index
);

const ueec_ir_symbol *ueec_ir_module_find_symbol(
    const ueec_ir_module *module,
    uint64_t id
);

const ueec_ir_symbol *
ueec_ir_module_find_source_symbol(
    const ueec_ir_module *module,
    uint64_t source_table_index,
    uint64_t source_index
);

size_t ueec_ir_module_symbol_name_bytes(
    const ueec_ir_module *module
);


/*
 * Transfers relocation ownership on success.
 * On failure, the relocation and module remain unchanged.
 */
ueec_ir_status ueec_ir_module_add_relocation(
    ueec_ir_module *module,
    ueec_ir_relocation **relocation
);

size_t ueec_ir_module_relocation_count(
    const ueec_ir_module *module
);

const ueec_ir_relocation *
ueec_ir_module_relocation_at(
    const ueec_ir_module *module,
    size_t index
);

const ueec_ir_relocation *
ueec_ir_module_find_relocation(
    const ueec_ir_module *module,
    uint64_t id
);

const ueec_ir_relocation *
ueec_ir_module_find_source_relocation(
    const ueec_ir_module *module,
    uint64_t source_table_index,
    uint64_t source_index
);

#endif

#ifndef UEEC_ELF_PLAN_H
#define UEEC_ELF_PLAN_H

#include "ir_module.h"
#include "ueec_writer.h"

#include <stdbool.h>

#define UEEC_PLAN_MAX_RUNTIME_SECTIONS 32u
#define UEEC_PLAN_MAX_SECTIONS 36u

typedef struct {
    ueec_writer_section sections[UEEC_PLAN_MAX_SECTIONS];
    uint64_t section_ids[UEEC_PLAN_MAX_SECTIONS];
    uint8_t *owned[UEEC_PLAN_MAX_SECTIONS];

    size_t section_count;
    size_t relocation_count;
    size_t import_count;
} ueec_elf_plan;

typedef struct {
    const char *library;
    char *const *names;
    size_t count;
} ueec_elf_import_policy;

bool ueec_elf_plan_build(
    const ueec_ir_module *module,
    const ueec_ir_section *code,
    const ueec_elf_import_policy *imports,
    ueec_elf_plan *plan
);

bool ueec_elf_plan_add_exports(
    const ueec_ir_module *module,
    ueec_elf_plan *plan,
    char *const *names,
    size_t count
);

void ueec_elf_plan_destroy(
    ueec_elf_plan *plan
);

#endif

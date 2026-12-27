#include "ueec_elf_plan.h"
#include "ueec_reloc_flat16.h"
#include "ueec_export_flat16.h"
#include "ueec_import16.h"

#include <elf.h>
#include <stdlib.h>
#include <string.h>

void ueec_elf_plan_destroy(
    ueec_elf_plan *plan
)
{
    if (!plan)
        return;

    for (size_t i = 0;
         i < UEEC_PLAN_MAX_SECTIONS;
         ++i)
        free(plan->owned[i]);

    memset(plan, 0, sizeof(*plan));
}

static bool add_section(
    ueec_elf_plan *plan,
    const ueec_ir_section *section,
    uint16_t type
)
{
    if (plan->section_count >
        UEEC_PLAN_MAX_RUNTIME_SECTIONS)
        return false;

    const ueec_ir_section_desc *desc =
        ueec_ir_section_get_desc(section);

    ueec_ir_payload_view payload;

    if (ueec_ir_payload_get(
            ueec_ir_section_get_payload(section),
            &payload
        ) != UEEC_IR_OK ||
        payload.logical_size == 0 ||
        payload.logical_size > UINT16_MAX)
        return false;

    if (type == UEEC_SECTION_UNINIT_DATA) {

        if (desc->source_type != SHT_NOBITS ||
            payload.kind != UEEC_IR_PAYLOAD_ZERO_FILL ||
            payload.file_size != 0 ||
            payload.data != NULL)
            return false;

    } else {

        if (desc->source_type != SHT_PROGBITS ||
            payload.kind != UEEC_IR_PAYLOAD_FILE ||
            payload.data == NULL ||
            payload.file_size != payload.logical_size)
            return false;
    }

    uint32_t required = UEEC_IR_SECTION_ALLOC;

    if (type == UEEC_SECTION_CODE)
        required |= UEEC_IR_SECTION_EXEC;

    if (type == UEEC_SECTION_INIT_DATA ||
        type == UEEC_SECTION_UNINIT_DATA)
        required |= UEEC_IR_SECTION_WRITE;

    if (desc->attributes != required)
        return false;

    size_t index = plan->section_count++;

    plan->section_ids[index] = desc->id;

    plan->sections[index].header.type = type;

    plan->sections[index].header.section_size =
        payload.logical_size;

    plan->sections[index].header.data_size =
        payload.logical_size;

    plan->sections[index].payload = payload.data;

    plan->sections[index].payload_size =
        payload.file_size;

    return true;
}

static size_t find_section(
    const ueec_elf_plan *plan,
    uint64_t section_id
)
{
    for (size_t i = 1;
         i < plan->section_count;
         ++i) {

        if (plan->section_ids[i] == section_id)
            return i;
    }

    return 0;
}

static bool section_relative_value(
    uint64_t value,
    int64_t addend,
    uint64_t *result
)
{
    if (addend >= 0) {

        uint64_t positive = (uint64_t)addend;

        if (value > UINT64_MAX - positive)
            return false;

        *result = value + positive;

    } else {

        uint64_t magnitude =
            (uint64_t)(-(addend + 1)) + 1u;

        if (value < magnitude)
            return false;

        *result = value - magnitude;
    }

    return true;
}

static void write_u64_le(
    uint8_t *data,
    uint64_t value
)
{
    for (unsigned i = 0; i < 8; ++i)
        data[i] = (uint8_t)(value >> (8u * i));
}

static bool convert_relocations(
    const ueec_ir_module *module,
    ueec_elf_plan *plan,
    bool allow_imports
)
{
    size_t count =
        ueec_ir_module_relocation_count(module);

    if (count == 0)
        return true;

    if (count > UEEC_IR_MAX_RELOCATIONS)
        return false;

    ueec_flat16_record *records =
        calloc(count, sizeof(*records));

    if (!records)
        return false;

    /*
     * Detect overlapping eight-byte patch fields.
     * FLAT16 permits starting offsets 0..4095.
     */
    uint8_t used[33][513] = {0};

    bool ok = false;
    size_t local_count = 0;

    for (size_t i = 0; i < count; ++i) {

        const ueec_ir_relocation *relocation =
            ueec_ir_module_relocation_at(module, i);

        const ueec_ir_relocation_desc *rel =
            ueec_ir_relocation_get_desc(relocation);

        if (allow_imports) {

            const ueec_ir_symbol *candidate =
                ueec_ir_module_find_symbol(
                    module, rel->symbol_id
                );

            if (!candidate)
                goto done;

            if (ueec_ir_symbol_get_desc(candidate)->state ==
                UEEC_IR_SYMBOL_UNDEFINED)
                continue;
        }

        if (rel->source_namespace.format != UEEC_IR_SOURCE_ELF ||
            rel->source_namespace.machine != EM_X86_64 ||
            rel->source_namespace.object_class != ELFCLASS64 ||
            rel->source_namespace.encoding != ELFDATA2LSB ||
            rel->type != R_X86_64_64 ||
            rel->addend_kind != UEEC_IR_RELOC_ADDEND_EXPLICIT ||
            (rel->field_size != 0 && rel->field_size != 8) ||
            rel->offset > 4095)
            goto done;

        const ueec_ir_symbol *symbol =
            ueec_ir_module_find_symbol(
                module, rel->symbol_id
            );

        if (!symbol)
            goto done;

        const ueec_ir_symbol_desc *sym =
            ueec_ir_symbol_get_desc(symbol);

        if (sym->state != UEEC_IR_SYMBOL_SECTION_RELATIVE)
            goto done;

        if (sym->type != UEEC_IR_SYMBOL_TYPE_SECTION &&
            sym->type != UEEC_IR_SYMBOL_TYPE_OBJECT &&
            sym->type != UEEC_IR_SYMBOL_TYPE_FUNC &&
            sym->type != UEEC_IR_SYMBOL_TYPE_NOTYPE)
            goto done;

        size_t target = find_section(
            plan, rel->target_section_id
        );

        size_t source = find_section(
            plan, sym->section_id
        );

        if (!target || !source)
            goto done;

        ueec_writer_section *dst =
            &plan->sections[target];

        const ueec_writer_section *src =
            &plan->sections[source];

        if (dst->header.type != UEEC_SECTION_INIT_DATA &&
            dst->header.type != UEEC_SECTION_CONSTANT_DATA)
            goto done;

        size_t patch = (size_t)rel->offset;

        if (patch > dst->payload_size ||
            8u > dst->payload_size - patch)
            goto done;

        uint64_t value;

        if (!section_relative_value(
                sym->value,
                rel->addend,
                &value
            ) ||
            value >= src->header.section_size)
            goto done;

        for (size_t j = patch; j < patch + 8u; ++j) {

            uint8_t mask =
                (uint8_t)(1u << (j % 8u));

            if (used[target][j / 8u] & mask)
                goto done;

            used[target][j / 8u] |= mask;
        }

        /*
         * Copy on first patch.
         * Never modify the original IR payload.
         */
        if (!plan->owned[target]) {

            plan->owned[target] =
                malloc(dst->payload_size);

            if (!plan->owned[target])
                goto done;

            memcpy(
                plan->owned[target],
                dst->payload,
                dst->payload_size
            );

            dst->payload = plan->owned[target];
        }

        /*
         * Historical ABS64 uses the section-relative
         * addend stored in the destination field.
         */

        write_u64_le(
            plan->owned[target] + patch,
            value
        );

        records[local_count++] = (ueec_flat16_record) {
            .target_section = (uint8_t)target,
            .source_section = (uint8_t)source,
            .offset = (uint16_t)patch,
            .type = 1
        };
    }

    if (local_count == 0) {
        ok = true;
        goto done;
    }

    size_t size;

    if (!ueec_flat16_size(records, local_count, &size) ||
        size > UINT16_MAX ||
        plan->section_count >= UEEC_PLAN_MAX_SECTIONS)
        goto done;

    size_t index = plan->section_count;

    plan->owned[index] = malloc(size);

    if (!plan->owned[index])
        goto done;

    size_t written = 0;

    if (!ueec_flat16_encode(
            records, local_count,
            UEEC_ENDIAN_LITTLE,
            plan->owned[index],
            size,
            &written
        ) ||
        written != size)
        goto done;

    plan->sections[index] = (ueec_writer_section) {
        .header = {
            .type = UEEC_SECTION_RELOCATION,
            .section_size = size,
            .data_size = size
        },
        .payload = plan->owned[index],
        .payload_size = size
    };

    ++plan->section_count;

    plan->relocation_count = local_count;

    ok = true;

done:

    free(records);

    return ok;
}

static bool convert_imports(
    const ueec_ir_module *module,
    ueec_elf_plan *plan,
    const ueec_elf_import_policy *policy
)
{
    if (!policy->library ||
        !policy->names ||
        policy->count == 0 ||
        policy->count > UEEC_IR_MAX_SYMBOLS)
        return false;

    size_t library_length =
        strlen(policy->library);

    if (library_length == 0 ||
        library_length > UINT16_MAX)
        return false;

    for (size_t i = 0; i < policy->count; ++i) {

        if (!policy->names[i] ||
            strlen(policy->names[i]) == 0 ||
            strlen(policy->names[i]) > UINT16_MAX)
            return false;
    }

    size_t count =
        ueec_ir_module_relocation_count(module);

    if (count == 0 ||
        count > UEEC_IR_MAX_RELOCATIONS)
        return false;

    ueec_import_record16 *records =
        calloc(count, sizeof(*records));

    bool *matched =
        calloc(policy->count, sizeof(*matched));

    bool ok = false;
    size_t import_count = 0;

    uint8_t *payload = NULL;

    if (!records || !matched)
        goto done;

    for (size_t i = 0; i < count; ++i) {

        const ueec_ir_relocation *relocation =
            ueec_ir_module_relocation_at(module, i);

        const ueec_ir_relocation_desc *rel =
            ueec_ir_relocation_get_desc(relocation);

        const ueec_ir_symbol *symbol =
            ueec_ir_module_find_symbol(
                module, rel->symbol_id
            );

        if (!symbol)
            goto done;

        const ueec_ir_symbol_desc *sym =
            ueec_ir_symbol_get_desc(symbol);

        if (sym->state != UEEC_IR_SYMBOL_UNDEFINED)
            continue;

        if (rel->source_namespace.format != UEEC_IR_SOURCE_ELF ||
            rel->source_namespace.machine != EM_X86_64 ||
            rel->source_namespace.object_class != ELFCLASS64 ||
            rel->source_namespace.encoding != ELFDATA2LSB ||
            rel->type != R_X86_64_64 ||
            rel->addend_kind != UEEC_IR_RELOC_ADDEND_EXPLICIT ||
            rel->addend != 0 ||
            (rel->field_size != 0 && rel->field_size != 8))
            goto done;


        if (sym->state != UEEC_IR_SYMBOL_UNDEFINED ||
            sym->binding != UEEC_IR_SYMBOL_BIND_GLOBAL ||
            sym->visibility != UEEC_IR_SYMBOL_VIS_DEFAULT ||
            sym->value != 0)
            goto done;

        if (sym->type != UEEC_IR_SYMBOL_TYPE_NOTYPE &&
            sym->type != UEEC_IR_SYMBOL_TYPE_FUNC &&
            sym->type != UEEC_IR_SYMBOL_TYPE_OBJECT)
            goto done;

        ueec_ir_name_view name =
            ueec_ir_symbol_get_name(symbol);

        if (!name.data || name.length == 0 ||
            name.length > UINT16_MAX)
            goto done;

        /*
         * The dependency is explicitly provided
         * through the import policy.
         */

        size_t selection = policy->count;

        for (size_t j = 0;
             j < policy->count;
             ++j) {

            size_t length =
                strlen(policy->names[j]);

            if (name.length == length &&
                memcmp(
                    name.data,
                    policy->names[j],
                    length
                ) == 0) {

                if (selection != policy->count)
                    goto done;

                selection = j;
            }
        }

        if (selection == policy->count)
            goto done;

        matched[selection] = true;

        size_t target = find_section(
            plan, rel->target_section_id
        );

        if (!target ||
            target > UEEC_PLAN_MAX_RUNTIME_SECTIONS)
            goto done;

        ueec_writer_section *dst =
            &plan->sections[target];

        if (dst->header.type != UEEC_SECTION_INIT_DATA ||
            rel->offset > UINT16_MAX ||
            rel->offset % 8u != 0 ||
            rel->offset > dst->payload_size ||
            8u > dst->payload_size - (size_t)rel->offset)
            goto done;

        /*
         * Import slots are zero before binding.
         * Preserve the original IR payload.
         */

        if (!plan->owned[target]) {

            plan->owned[target] =
                malloc(dst->payload_size);

            if (!plan->owned[target])
                goto done;

            memcpy(
                plan->owned[target],
                dst->payload,
                dst->payload_size
            );

            dst->payload = plan->owned[target];
        }

        memset(
            plan->owned[target] + (size_t)rel->offset,
            0,
            8
        );

        records[import_count++] = (ueec_import_record16) {
            .kind = UEEC_IMPORT_BY_NAME,
            .section = (uint16_t)target,
            .offset = (uint16_t)rel->offset,
            .name = (const uint8_t *)name.data,
            .name_length = name.length
        };
    }

    for (size_t i = 0; i < policy->count; ++i) {

        if (!matched[i])
            goto done;
    }

    ueec_import_library16 library = {
        .name = (const uint8_t *)policy->library,
        .name_length = library_length,
        .records = records,
        .record_count = import_count
    };

    size_t size;

    if (!ueec_import16_size(
            &library, 1, &size
        ) ||
        plan->section_count >= UEEC_PLAN_MAX_SECTIONS)
        goto done;

    payload = malloc(size);

    if (!payload)
        goto done;

    size_t written = 0;

    if (!ueec_import16_encode(
            &library, 1,
            UEEC_ENDIAN_LITTLE,
            payload, size, &written
        ) ||
        written != size)
        goto done;

    size_t index = plan->section_count++;

    plan->owned[index] = payload;

    plan->sections[index] =
        (ueec_writer_section) {
            .header = {
                .type = UEEC_SECTION_IMPORT,
                .section_size = size,
                .data_size = size
            },
            .payload = payload,
            .payload_size = size
        };

    payload = NULL;

    plan->import_count = import_count;

    ok = true;

done:

    free(payload);
    free(records);
    free(matched);

    return ok;
}

typedef struct {
    uint64_t section_id;
    uint64_t offset;
} ueec_patch_slot;

static int compare_patch_slots(
    const void *left,
    const void *right
)
{
    const ueec_patch_slot *a = left;
    const ueec_patch_slot *b = right;

    if (a->section_id != b->section_id)
        return (a->section_id > b->section_id) -
               (a->section_id < b->section_id);

    return (a->offset > b->offset) -
           (a->offset < b->offset);
}

static bool mixed_slots_disjoint(
    const ueec_ir_module *module
)
{
    size_t count =
        ueec_ir_module_relocation_count(module);

    if (count == 0)
        return true;

    if (count > UEEC_IR_MAX_RELOCATIONS ||
        count > SIZE_MAX / sizeof(ueec_patch_slot))
        return false;

    ueec_patch_slot *slots =
        malloc(count * sizeof(*slots));

    if (!slots)
        return false;

    for (size_t i = 0; i < count; ++i) {

        const ueec_ir_relocation_desc *rel =
            ueec_ir_relocation_get_desc(
                ueec_ir_module_relocation_at(module, i)
            );

        if (rel->type != R_X86_64_64) {
            free(slots);
            return false;
        }

        slots[i] = (ueec_patch_slot) {
            .section_id = rel->target_section_id,
            .offset = rel->offset
        };
    }

    qsort(
        slots, count,
        sizeof(*slots),
        compare_patch_slots
    );

    bool ok = true;

    for (size_t i = 1; i < count; ++i) {

        if (slots[i].section_id ==
            slots[i - 1].section_id &&
            slots[i].offset -
                slots[i - 1].offset < 8u) {

            ok = false;
            break;
        }
    }

    free(slots);

    return ok;
}

bool ueec_elf_plan_build(
    const ueec_ir_module *module,
    const ueec_ir_section *code,
    const ueec_elf_import_policy *imports,
    ueec_elf_plan *plan
)
{
    if (!module || !code || !plan)
        return false;

    memset(plan, 0, sizeof(*plan));

    /* HEADER is implicit local section zero. */
    plan->section_count = 1;

    if (!add_section(
            plan, code, UEEC_SECTION_CODE
        ))
        goto fail;

    /*
     * Deterministic order for this converter:
     * CODE, CONSTANT_DATA, INIT_DATA, UNINIT_DATA, RELOCATION.
     */

    const struct {
        ueec_ir_section_kind kind;
        uint16_t type;
    } categories[] = {
        {
            UEEC_IR_SECTION_RODATA,
            UEEC_SECTION_CONSTANT_DATA
        },
        {
            UEEC_IR_SECTION_DATA,
            UEEC_SECTION_INIT_DATA
        },
        {
            UEEC_IR_SECTION_BSS,
            UEEC_SECTION_UNINIT_DATA
        }
    };

    for (size_t c = 0;
         c < sizeof(categories) / sizeof(categories[0]);
         ++c) {

        for (size_t i = 0;
             i < ueec_ir_module_section_count(module);
             ++i) {

            const ueec_ir_section *section =
                ueec_ir_module_section_at(module, i);

            const ueec_ir_section_desc *desc =
                ueec_ir_section_get_desc(section);

            if (!(desc->attributes & UEEC_IR_SECTION_ALLOC) ||
                desc->source_size == 0 ||
                desc->kind != categories[c].kind)
                continue;

            if (!add_section(
                    plan, section, categories[c].type
                ))
                goto fail;
        }
    }

    /*
     * Reject every nonempty allocated section
     * that has not been mapped.
     */

    for (size_t i = 0;
         i < ueec_ir_module_section_count(module);
         ++i) {

        const ueec_ir_section *section =
            ueec_ir_module_section_at(module, i);

        const ueec_ir_section_desc *desc =
            ueec_ir_section_get_desc(section);

        if ((desc->attributes & UEEC_IR_SECTION_ALLOC) &&
            desc->source_size != 0 &&
            !find_section(plan, desc->id))
            goto fail;
    }

    if (imports) {

        if (!mixed_slots_disjoint(module) ||
            !convert_relocations(module, plan, true) ||
            !convert_imports(module, plan, imports))
            goto fail;

    } else {

        if (!convert_relocations(module, plan, false))
            goto fail;
    }

    return true;

fail:

    ueec_elf_plan_destroy(plan);
    return false;
}

static const ueec_ir_symbol_desc *find_export_symbol(
    const ueec_ir_module *module,
    const char *name,
    size_t length
)
{
    const ueec_ir_symbol_desc *found = NULL;

    for (size_t i = 0;
         i < ueec_ir_module_symbol_count(module);
         ++i) {

        const ueec_ir_symbol *symbol =
            ueec_ir_module_symbol_at(module, i);

        const ueec_ir_symbol_desc *desc =
            ueec_ir_symbol_get_desc(symbol);

        ueec_ir_name_view view =
            ueec_ir_symbol_get_name(symbol);

        if (desc->state != UEEC_IR_SYMBOL_SECTION_RELATIVE ||
            desc->binding != UEEC_IR_SYMBOL_BIND_GLOBAL ||
            desc->visibility != UEEC_IR_SYMBOL_VIS_DEFAULT)
            continue;

        if (desc->type != UEEC_IR_SYMBOL_TYPE_FUNC &&
            desc->type != UEEC_IR_SYMBOL_TYPE_OBJECT)
            continue;

        if (!view.data ||
            view.length != length ||
            memcmp(view.data, name, length) != 0)
            continue;

        if (found)
            return NULL;

        found = desc;
    }

    return found;
}

bool ueec_elf_plan_add_exports(
    const ueec_ir_module *module,
    ueec_elf_plan *plan,
    char *const *names,
    size_t count
)
{
    if (!module || !plan || !names ||
        count == 0 ||
        count > UEEC_IR_MAX_SYMBOLS ||
        plan->section_count < 2 ||
        plan->section_count >= UEEC_PLAN_MAX_SECTIONS)
        return false;

    for (size_t i = 1;
         i < plan->section_count;
         ++i) {

        if (plan->sections[i].header.type ==
            UEEC_SECTION_EXPORT)
            return false;
    }

    ueec_export_record16 *records =
        calloc(count, sizeof(*records));

    if (!records)
        return false;

    bool ok = false;
    uint8_t *payload = NULL;

    for (size_t i = 0; i < count; ++i) {

        if (!names[i])
            goto done;

        size_t length = strlen(names[i]);

        if (length == 0 || length > 2047)
            goto done;

        const ueec_ir_symbol_desc *symbol =
            find_export_symbol(
                module, names[i], length
            );

        if (!symbol)
            goto done;

        size_t section = find_section(
            plan, symbol->section_id
        );

        if (!section ||
            section > UEEC_PLAN_MAX_RUNTIME_SECTIONS ||
            symbol->value > UINT16_MAX)
            goto done;

        const ueec_writer_section *src =
            &plan->sections[section];

        if (symbol->value >= src->header.data_size ||
            symbol->size >
                src->header.data_size - symbol->value)
            goto done;

        if (symbol->type == UEEC_IR_SYMBOL_TYPE_FUNC &&
            src->header.type != UEEC_SECTION_CODE)
            goto done;

        if (symbol->type == UEEC_IR_SYMBOL_TYPE_OBJECT &&
            src->header.type != UEEC_SECTION_INIT_DATA &&
            src->header.type != UEEC_SECTION_CONSTANT_DATA &&
            src->header.type != UEEC_SECTION_UNINIT_DATA)
            goto done;

        records[i] = (ueec_export_record16) {
            .section = (uint8_t)section,
            .offset = (uint16_t)symbol->value,
            .name = (const uint8_t *)names[i],
            .name_length = length
        };
    }

    size_t size;

    if (!ueec_export_flat16_size(
            records, count, &size
        ))
        goto done;

    payload = malloc(size);

    if (!payload)
        goto done;

    size_t written = 0;

    if (!ueec_export_flat16_encode(
            records, count,
            UEEC_ENDIAN_LITTLE,
            payload, size, &written
        ) ||
        written != size)
        goto done;

    size_t index = plan->section_count++;

    plan->owned[index] = payload;

    plan->sections[index] =
        (ueec_writer_section) {
            .header = {
                .type = UEEC_SECTION_EXPORT,
                .section_size = size,
                .data_size = size
            },
            .payload = payload,
            .payload_size = size
        };

    payload = NULL;

    ok = true;

done:

    free(payload);
    free(records);

    return ok;
}

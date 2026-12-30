#include "ueec_patch_plan.h"

#include <stdlib.h>

static int compare_patches(
    const void *left,
    const void *right
)
{
    const ueec_patch_record *a = left;
    const ueec_patch_record *b = right;

    return
        (a->destination_address >
         b->destination_address) -
        (a->destination_address <
         b->destination_address);
}

static ueec_patch_plan_status validate_record(
    const ueec_patch_record *record
)
{
    if (record->kind != UEEC_PATCH_LOCAL &&
        record->kind != UEEC_PATCH_IMPORT)
        return UEEC_PATCH_PLAN_INVALID_RECORD;

    if (record->consumer_id > UEEC_REGISTRY_CAPACITY ||
        record->provider_id > UEEC_REGISTRY_CAPACITY ||
        record->destination_local_section == 0 ||
        record->destination_global_section == 0 ||
        record->source_local_section == 0 ||
        record->source_global_section == 0)
        return UEEC_PATCH_PLAN_INVALID_RECORD;

    if (record->kind == UEEC_PATCH_LOCAL &&
        record->consumer_id != record->provider_id)
        return UEEC_PATCH_PLAN_INVALID_RECORD;

    if (record->kind == UEEC_PATCH_IMPORT &&
        record->provider_id == UEEC_DEPENDENCY_ROOT)
        return UEEC_PATCH_PLAN_INVALID_RECORD;

    if (record->kind == UEEC_PATCH_IMPORT &&
        record->destination_address %
            UEEC_ABS64_WIDTH != 0)
        return UEEC_PATCH_PLAN_INVALID_RECORD;

    if (record->destination_address >
            UINT64_MAX - (UEEC_ABS64_WIDTH - 1u) ||
        record->destination_offset >
            UINT64_MAX - (UEEC_ABS64_WIDTH - 1u))
        return UEEC_PATCH_PLAN_OVERFLOW;

    return UEEC_PATCH_PLAN_OK;
}

void ueec_patch_plan_destroy(
    ueec_patch_plan *plan
)
{
    if (!plan)
        return;

    free(plan->patches);

    *plan = (ueec_patch_plan){0};
}

ueec_patch_plan_status ueec_patch_plan_build(
    const ueec_local_plan_entry *locals,
    size_t local_count,
    const ueec_import_relocation_plan *imports,
    ueec_patch_plan *result
)
{
    if (!imports || !result ||
        result->count || result->patches ||
        (local_count && !locals) ||
        local_count > UEEC_DEPENDENCY_MAX_NODES ||
        (imports->count && !imports->patches))
        return UEEC_PATCH_PLAN_INVALID_ARGUMENT;

    size_t maximum =
        SIZE_MAX / sizeof(ueec_patch_record);

    size_t count = imports->count;

    if (count > maximum)
        return UEEC_PATCH_PLAN_OVERFLOW;

    bool seen[UEEC_DEPENDENCY_MAX_NODES] = {0};

    for (size_t i = 0; i < local_count; ++i) {

        const ueec_local_plan_entry *entry =
            &locals[i];

        if (entry->id > UEEC_REGISTRY_CAPACITY ||
            !entry->plan ||
            !entry->plan->package ||
            (entry->plan->count &&
             !entry->plan->patches))
            return UEEC_PATCH_PLAN_INVALID_ARGUMENT;

        if (seen[entry->id])
            return UEEC_PATCH_PLAN_INVALID_ARGUMENT;

        seen[entry->id] = true;

        if (entry->plan->count > maximum - count)
            return UEEC_PATCH_PLAN_OVERFLOW;

        count += entry->plan->count;
    }

    ueec_patch_plan plan = {0};

    if (count != 0) {

        plan.patches =
            malloc(count * sizeof(*plan.patches));

        if (!plan.patches)
            return UEEC_PATCH_PLAN_OUT_OF_MEMORY;
    }

    for (size_t i = 0; i < local_count; ++i) {

        const ueec_local_plan_entry *entry =
            &locals[i];

        for (size_t j = 0;
             j < entry->plan->count;
             ++j) {

            const ueec_relocation_patch *p =
                &entry->plan->patches[j];

            plan.patches[plan.count++] =
                (ueec_patch_record) {
                    .kind = UEEC_PATCH_LOCAL,

                    .consumer_id = entry->id,

                    .destination_local_section =
                        p->destination_local_section,

                    .destination_global_section =
                        p->destination_global_section,

                    .destination_offset =
                        p->destination_offset,

                    .destination_address =
                        p->destination_address,

                    .provider_id = entry->id,

                    .source_local_section =
                        p->source_local_section,

                    .source_global_section =
                        p->source_global_section,

                    .source_offset =
                        p->source_offset,

                    .value = p->value
                };
        }
    }

    for (size_t i = 0; i < imports->count; ++i) {

        const ueec_import_patch *p =
            &imports->patches[i];

        plan.patches[plan.count++] =
            (ueec_patch_record) {
                .kind = UEEC_PATCH_IMPORT,

                .consumer_id = p->consumer_id,

                .destination_local_section =
                    p->destination_local_section,

                .destination_global_section =
                    p->destination_global_section,

                .destination_offset =
                    p->destination_offset,

                .destination_address =
                    p->destination_address,

                .provider_id = p->provider_id,

                .source_local_section =
                    p->symbol.local_section,

                .source_global_section =
                    p->symbol.global_section,

                .source_offset =
                    p->symbol.offset,

                .value = p->value
            };
    }

    ueec_patch_plan_status status =
        UEEC_PATCH_PLAN_OK;

    for (size_t i = 0; i < plan.count; ++i) {

        status = validate_record(&plan.patches[i]);

        if (status != UEEC_PATCH_PLAN_OK)
            goto failed;
    }

    if (plan.count > 1) {

        qsort(
            plan.patches,
            plan.count,
            sizeof(*plan.patches),
            compare_patches
        );

        for (size_t i = 1; i < plan.count; ++i) {

            uint64_t previous =
                plan.patches[i - 1].destination_address;

            uint64_t current =
                plan.patches[i].destination_address;

            if (current - previous < UEEC_ABS64_WIDTH) {

                status = UEEC_PATCH_PLAN_CONFLICT;

                goto failed;
            }
        }
    }

    *result = plan;

    return UEEC_PATCH_PLAN_OK;

failed:

    ueec_patch_plan_destroy(&plan);

    return status;
}

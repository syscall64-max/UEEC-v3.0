#include "ueec_patch_apply.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t *destination;

    uint64_t value;

} prepared_write;

static int compare_address(
    const void *left,
    const void *right
)
{
    const ueec_patch_buffer *a = left;
    const ueec_patch_buffer *b = right;

    return (a->address > b->address) -
           (a->address < b->address);
}

static int compare_pointer(
    const void *left,
    const void *right
)
{
    const ueec_patch_buffer *a = left;
    const ueec_patch_buffer *b = right;

    uintptr_t x = (uintptr_t)a->data;
    uintptr_t y = (uintptr_t)b->data;

    return (x > y) - (x < y);
}

static int compare_identity(
    const void *left,
    const void *right
)
{
    const ueec_patch_buffer *a = left;
    const ueec_patch_buffer *b = right;

    if (a->consumer_id != b->consumer_id) {
        return (a->consumer_id > b->consumer_id) -
               (a->consumer_id < b->consumer_id);
    }

    return (a->local_section > b->local_section) -
           (a->local_section < b->local_section);
}

static const ueec_patch_buffer *find_buffer(
    const ueec_patch_buffer *buffers,
    size_t count,
    const ueec_patch_record *patch
)
{
    if (count == 0)
        return NULL;

    ueec_patch_buffer key = {
        .consumer_id = patch->consumer_id,
        .local_section =
            patch->destination_local_section
    };

    return bsearch(
        &key,
        buffers,
        count,
        sizeof(*buffers),
        compare_identity
    );
}

static ueec_apply_status validate_buffers(
    ueec_patch_buffer *buffers,
    size_t count
)
{
    for (size_t i = 0; i < count; ++i) {

        const ueec_patch_buffer *b = &buffers[i];

        if (!b->data ||
            b->size == 0 ||
            b->consumer_id > UEEC_REGISTRY_CAPACITY ||
            b->local_section == 0 ||
            b->local_section >= UEEC_MAX_PACKAGE_SECTIONS ||
            b->global_section == 0)
            return UEEC_APPLY_INVALID_BUFFER;

        uint64_t logical_last =
            (uint64_t)(b->size - 1);

        uintptr_t host_last =
            (uintptr_t)(b->size - 1);

        if ((size_t)logical_last != b->size - 1 ||
            (size_t)host_last != b->size - 1 ||
            logical_last > UINT64_MAX - b->address ||
            host_last >
                UINTPTR_MAX - (uintptr_t)b->data)
            return UEEC_APPLY_OVERFLOW;
    }

    if (count < 2)
        return UEEC_APPLY_OK;

    qsort(
        buffers, count, sizeof(*buffers),
        compare_address
    );

    for (size_t i = 1; i < count; ++i) {

        if (buffers[i].address -
            buffers[i - 1].address <
                (uint64_t)buffers[i - 1].size)
            return UEEC_APPLY_OVERLAP;
    }

    qsort(
        buffers, count, sizeof(*buffers),
        compare_pointer
    );

    for (size_t i = 1; i < count; ++i) {

        uintptr_t a =
            (uintptr_t)buffers[i - 1].data;

        uintptr_t b =
            (uintptr_t)buffers[i].data;

        if (b - a < buffers[i - 1].size)
            return UEEC_APPLY_OVERLAP;
    }

    qsort(
        buffers, count, sizeof(*buffers),
        compare_identity
    );

    for (size_t i = 1; i < count; ++i) {

        if (compare_identity(
                &buffers[i - 1], &buffers[i]
            ) == 0)
            return UEEC_APPLY_INVALID_BUFFER;
    }

    return UEEC_APPLY_OK;
}

static ueec_apply_status prepare_patch(
    const ueec_patch_record *patch,
    const ueec_patch_buffer *buffers,
    size_t count,
    prepared_write *result
)
{
    if (patch->kind != UEEC_PATCH_LOCAL &&
        patch->kind != UEEC_PATCH_IMPORT)
        return UEEC_APPLY_INVALID_PATCH;

    if (patch->consumer_id > UEEC_REGISTRY_CAPACITY ||
        patch->provider_id > UEEC_REGISTRY_CAPACITY ||
        patch->destination_local_section == 0 ||
        patch->destination_global_section == 0 ||
        patch->source_local_section == 0 ||
        patch->source_global_section == 0)
        return UEEC_APPLY_INVALID_PATCH;

    if (patch->kind == UEEC_PATCH_LOCAL &&
        patch->consumer_id != patch->provider_id)
        return UEEC_APPLY_INVALID_PATCH;

    if (patch->kind == UEEC_PATCH_IMPORT &&
        (patch->provider_id == UEEC_DEPENDENCY_ROOT ||
         patch->destination_address %
            UEEC_ABS64_WIDTH != 0 ||
         patch->destination_offset %
            UEEC_ABS64_WIDTH != 0))
        return UEEC_APPLY_INVALID_PATCH;

    const ueec_patch_buffer *buffer =
        find_buffer(buffers, count, patch);

    if (!buffer)
        return UEEC_APPLY_MISSING_BUFFER;

    if (buffer->global_section !=
            patch->destination_global_section)
        return UEEC_APPLY_INVALID_BUFFER;

    size_t offset =
        (size_t)patch->destination_offset;

    if ((uint64_t)offset !=
            patch->destination_offset ||
        offset > buffer->size ||
        UEEC_ABS64_WIDTH > buffer->size - offset)
        return UEEC_APPLY_INVALID_OFFSET;

    if (patch->destination_address !=
            buffer->address + (uint64_t)offset)
        return UEEC_APPLY_ADDRESS_MISMATCH;

    *result = (prepared_write) {
        .destination = buffer->data + offset,
        .value = patch->value
    };

    return UEEC_APPLY_OK;
}

ueec_apply_status ueec_patch_apply(
    const ueec_patch_plan *plan,
    const ueec_patch_buffer *buffers,
    size_t buffer_count
)
{
    if (!plan ||
        (plan->count && !plan->patches) ||
        (buffer_count && !buffers))
        return UEEC_APPLY_INVALID_ARGUMENT;

    if (buffer_count >
            SIZE_MAX / sizeof(ueec_patch_buffer) ||
        plan->count >
            SIZE_MAX / sizeof(prepared_write))
        return UEEC_APPLY_OVERFLOW;

    ueec_patch_buffer *ordered = NULL;

    prepared_write *writes = NULL;

    if (buffer_count != 0) {

        ordered = malloc(
            buffer_count * sizeof(*ordered)
        );

        if (!ordered)
            return UEEC_APPLY_OUT_OF_MEMORY;

        memcpy(
            ordered, buffers,
            buffer_count * sizeof(*ordered)
        );
    }

    ueec_apply_status status =
        validate_buffers(ordered, buffer_count);

    if (status != UEEC_APPLY_OK)
        goto done;

    if (plan->count != 0) {

        writes = malloc(
            plan->count * sizeof(*writes)
        );

        if (!writes) {

            status = UEEC_APPLY_OUT_OF_MEMORY;

            goto done;
        }
    }

    for (size_t i = 0; i < plan->count; ++i) {

        const ueec_patch_record *patch =
            &plan->patches[i];

        if (i != 0) {

            uint64_t previous =
                plan->patches[i - 1]
                    .destination_address;

            if (patch->destination_address < previous ||
                patch->destination_address - previous <
                    UEEC_ABS64_WIDTH) {

                status = UEEC_APPLY_OVERLAP;

                goto done;
            }
        }

        status = prepare_patch(
            patch,
            ordered,
            buffer_count,
            &writes[i]
        );

        if (status != UEEC_APPLY_OK)
            goto done;
    }

    /*
     * Commit phase.
     *
     * All bounds, addresses and destination pointers
     * were validated before reaching this point.
     */

    for (size_t i = 0; i < plan->count; ++i) {

        (void)ueec_abs64_write(
            writes[i].destination,
            UEEC_ABS64_WIDTH,
            0,
            writes[i].value
        );
    }

done:

    free(writes);
    free(ordered);

    return status;
}

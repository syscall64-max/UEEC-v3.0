#include "ueec_link_names.h"

#include <stdlib.h>
#include <string.h>

static int compare_names(
    const void *left,
    const void *right
)
{
    const ueec_name_view *a = left;
    const ueec_name_view *b = right;

    size_t common =
        a->length < b->length
        ? a->length
        : b->length;

    int comparison = memcmp(
        a->data,
        b->data,
        common
    );

    if (comparison != 0)
        return comparison;

    return (a->length > b->length) -
           (a->length < b->length);
}

static bool valid_name(
    const ueec_name_view *name
)
{
    return name->data &&
           name->length > 0 &&
           name->length <= UINT8_MAX &&
           memchr(
               name->data,
               0,
               name->length
           ) == NULL;
}

void ueec_link_names_destroy(
    ueec_link_names *names
)
{
    if (!names)
        return;

    free(names->lengths);
    free(names->indexes);
    free(names->data);

    *names = (ueec_link_names){0};
}

ueec_link_names_status ueec_link_names_build(
    const ueec_link_input *inputs,
    size_t count,
    ueec_link_names *result
)
{
    if (!inputs || !result ||
        count == 0 ||
        count > UINT16_MAX ||
        result->name_count ||
        result->lengths ||
        result->index_count ||
        result->indexes ||
        result->data_size ||
        result->data)
        return UEEC_LINK_NAMES_INVALID_ARGUMENT;

    if (count > SIZE_MAX / sizeof(uint16_t) ||
        count > SIZE_MAX / sizeof(ueec_name_view))
        return UEEC_LINK_NAMES_OVERFLOW;

    size_t data_size = 0;

    for (size_t i = 0; i < count; ++i) {

        const ueec_name_view *name =
            &inputs[i].package.name;

        if (!valid_name(name))
            return UEEC_LINK_NAMES_INVALID_NAME;

        if (name->length > SIZE_MAX - data_size)
            return UEEC_LINK_NAMES_OVERFLOW;

        data_size += name->length;
    }

    /*
     * Sort temporary views only.
     *
     * The output name table remains in the
     * original package order.
     */

    ueec_name_view *ordered = malloc(
        count * sizeof(*ordered)
    );

    if (!ordered)
        return UEEC_LINK_NAMES_OUT_OF_MEMORY;

    for (size_t i = 0; i < count; ++i)
        ordered[i] = inputs[i].package.name;

    if (count > 1) {

        qsort(
            ordered,
            count,
            sizeof(*ordered),
            compare_names
        );

        for (size_t i = 1; i < count; ++i) {

            if (compare_names(
                    &ordered[i - 1],
                    &ordered[i]
                ) == 0) {

                free(ordered);

                return UEEC_LINK_NAMES_DUPLICATE_NAME;
            }
        }
    }

    free(ordered);

    ueec_link_names names = {
        .name_count = count,
        .index_count = count,
        .data_size = data_size
    };

    names.lengths = malloc(
        count * sizeof(*names.lengths)
    );

    names.indexes = malloc(
        count * sizeof(*names.indexes)
    );

    names.data = malloc(data_size);

    if (!names.lengths ||
        !names.indexes ||
        !names.data) {

        ueec_link_names_destroy(&names);

        return UEEC_LINK_NAMES_OUT_OF_MEMORY;
    }

    size_t position = 0;

    for (size_t i = 0; i < count; ++i) {

        const ueec_name_view *name =
            &inputs[i].package.name;

        names.lengths[i] =
            (uint8_t)name->length;

        names.indexes[i] =
            (uint16_t)i;

        memcpy(
            names.data + position,
            name->data,
            name->length
        );

        position += name->length;
    }

    ueec_wire_status validation =
        ueec_validate_names(
            names.lengths,
            names.name_count,
            names.indexes,
            names.index_count,
            names.data,
            names.data_size
        );

    if (validation != UEEC_WIRE_OK) {

        ueec_link_names_destroy(&names);

        return UEEC_LINK_NAMES_INVALID_NAME;
    }

    *result = names;

    return UEEC_LINK_NAMES_OK;
}

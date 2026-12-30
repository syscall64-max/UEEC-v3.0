#include "ueec_link_input.h"

#include <string.h>

static ueec_link_input_status from_wire(
    ueec_wire_status status
)
{
    switch (status) {

    case UEEC_WIRE_OK:
        return UEEC_LINK_INPUT_OK;

    case UEEC_WIRE_OUT_OF_MEMORY:
        return UEEC_LINK_INPUT_OUT_OF_MEMORY;

    default:
        return UEEC_LINK_INPUT_INVALID_CONTAINER;
    }
}

static ueec_link_input_status from_metadata(
    ueec_meta_status status
)
{
    switch (status) {

    case UEEC_META_OK:
        return UEEC_LINK_INPUT_OK;

    case UEEC_META_UNSUPPORTED_TARGET:
        return UEEC_LINK_INPUT_UNSUPPORTED_TARGET;

    case UEEC_META_OUT_OF_MEMORY:
        return UEEC_LINK_INPUT_OUT_OF_MEMORY;

    default:
        return UEEC_LINK_INPUT_INVALID_METADATA;
    }
}

ueec_link_input_status ueec_link_input_read(
    const uint8_t *data,
    size_t size,
    ueec_link_input *result
)
{
    if (!data || !result)
        return UEEC_LINK_INPUT_INVALID_ARGUMENT;

    ueec_link_input input = {0};

    ueec_link_input_status status =
        from_wire(
            ueec_read_container(
                data,
                size,
                &input.container
            )
        );

    if (status != UEEC_LINK_INPUT_OK)
        return status;

    if (input.container.metadata.header.packages != 1)
        return UEEC_LINK_INPUT_UNSUPPORTED_PACKAGE_COUNT;

    status = from_wire(
        ueec_meta_read_package(
            &input.container,
            0,
            &input.package
        )
    );

    if (status != UEEC_LINK_INPUT_OK)
        return status;

    status = from_metadata(
        ueec_validate_x86_64_profile(
            &input.package
        )
    );

    if (status != UEEC_LINK_INPUT_OK)
        return status;

    /*
     * Every non-HEADER local section must refer
     * to a distinct global section.
     */

    if (input.container.metadata.section_count !=
        input.package.section_count)
        return UEEC_LINK_INPUT_SHARED_SECTIONS;

    const ueec_name_view *name =
        &input.package.name;

    if (!name->data ||
        name->length == 0 ||
        name->length > UINT8_MAX ||
        memchr(name->data, 0, name->length))
        return UEEC_LINK_INPUT_INVALID_NAME;

    status = from_metadata(
        ueec_validate_package_metadata(
            &input.package,
            &input.summary
        )
    );

    if (status != UEEC_LINK_INPUT_OK)
        return status;

    *result = input;

    return UEEC_LINK_INPUT_OK;
}

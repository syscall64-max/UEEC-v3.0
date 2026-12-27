#include "ir_section.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

struct ueec_ir_section {

    ueec_ir_section_desc desc;

    char *name;
    size_t name_length;

    ueec_ir_payload *payload;

};

static bool valid_alignment(uint64_t alignment)
{
    return alignment == 0 ||
           (alignment & (alignment - 1)) == 0;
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
        return payload_kind == UEEC_IR_PAYLOAD_NONE;

    case UEEC_IR_SECTION_CODE:
    case UEEC_IR_SECTION_RODATA:
    case UEEC_IR_SECTION_DATA:
    case UEEC_IR_SECTION_METADATA:
        return payload_kind == UEEC_IR_PAYLOAD_FILE;

    case UEEC_IR_SECTION_BSS:
        return payload_kind ==
               UEEC_IR_PAYLOAD_ZERO_FILL;

    default:
        return false;
    }
}

ueec_ir_status ueec_ir_section_create(
    const ueec_ir_section_desc *desc,
    const char *name,
    size_t name_length,
    ueec_ir_payload **payload,
    ueec_ir_section **result
)
{
    if (!desc || !payload || !*payload ||
        !result || *result)
        return UEEC_IR_INVALID_ARGUMENT;

    if (!name && name_length != 0)
        return UEEC_IR_INVALID_ARGUMENT;

    if (name_length == SIZE_MAX)
        return UEEC_IR_OVERFLOW;

    if (name_length > UEEC_IR_MAX_SECTION_NAME)
        return UEEC_IR_LIMIT_EXCEEDED;

    if (desc->id == 0)
        return UEEC_IR_INVALID_SECTION;

    if (!valid_alignment(desc->alignment))
        return UEEC_IR_INVALID_SECTION;

    const uint32_t allowed_attributes =
        UEEC_IR_SECTION_ALLOC |
        UEEC_IR_SECTION_WRITE |
        UEEC_IR_SECTION_EXEC |
        UEEC_IR_SECTION_TLS;

    if (desc->attributes & ~allowed_attributes)
        return UEEC_IR_INVALID_SECTION;

    if (desc->kind == UEEC_IR_SECTION_INACTIVE &&
        desc->attributes != 0)
        return UEEC_IR_INVALID_SECTION;

    ueec_ir_payload_view view;

    ueec_ir_status status =
        ueec_ir_payload_get(*payload, &view);

    if (status != UEEC_IR_OK)
        return status;

    if (!compatible_payload(desc->kind, view.kind))
        return UEEC_IR_INVALID_SECTION;

    ueec_ir_section *section =
        malloc(sizeof(*section));

    if (!section)
        return UEEC_IR_OUT_OF_MEMORY;

    *section = (ueec_ir_section){
        .desc = *desc
    };

    if (name) {

        section->name = malloc(name_length + 1);

        if (!section->name) {
            free(section);
            return UEEC_IR_OUT_OF_MEMORY;
        }

        memcpy(section->name, name, name_length);

        section->name[name_length] = '\0';
        section->name_length = name_length;
    }

    section->payload = *payload;

    *payload = NULL;
    *result = section;

    return UEEC_IR_OK;
}

const ueec_ir_section_desc *ueec_ir_section_get_desc(
    const ueec_ir_section *section
)
{
    return section ? &section->desc : NULL;
}

ueec_ir_name_view ueec_ir_section_get_name(
    const ueec_ir_section *section
)
{
    if (!section)
        return (ueec_ir_name_view){0};

    return (ueec_ir_name_view){
        .data = section->name,
        .length = section->name_length
    };
}

const ueec_ir_payload *ueec_ir_section_get_payload(
    const ueec_ir_section *section
)
{
    return section ? section->payload : NULL;
}

void ueec_ir_section_destroy(
    ueec_ir_section **section
)
{
    if (!section || !*section)
        return;

    ueec_ir_payload_destroy(
        &(*section)->payload
    );

    free((*section)->name);

    free(*section);

    *section = NULL;
}

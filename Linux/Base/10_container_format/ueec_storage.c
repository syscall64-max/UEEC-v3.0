#include "ueec_storage.h"

ueec_wire_status ueec_get_section_storage(
    const ueec_sh64 *header,
    ueec_section_storage *result
)
{
    if (!header || !result)
        return UEEC_WIRE_INVALID_ARGUMENT;

    if (header->data_size > header->section_size)
        return UEEC_WIRE_INVALID_SECTION_SIZE;

    ueec_section_storage storage = {
        .logical_size = header->section_size,
        .meaningful_size = header->data_size,
        .padding_size =
            header->section_size - header->data_size
    };

    switch (header->type) {

    case UEEC_SECTION_HEADER:
        storage.kind = UEEC_STORAGE_HEADER;
        break;

    case UEEC_SECTION_UNINIT_DATA:
    case UEEC_SECTION_STACK:
    case UEEC_SECTION_HEAP:
        storage.kind = UEEC_STORAGE_MEMORY;
        break;

    case UEEC_SECTION_CODE:
    case UEEC_SECTION_INIT_DATA:
    case UEEC_SECTION_CONSTANT_DATA:
    case UEEC_SECTION_RELOCATION:
    case UEEC_SECTION_EXPORT:
    case UEEC_SECTION_IMPORT:
    case UEEC_SECTION_DEBUG:
    case UEEC_SECTION_TLS:
    case UEEC_SECTION_RESOURCE:
    case UEEC_SECTION_METADATA:
        storage.kind = UEEC_STORAGE_FILE;
        break;

    default:
        return UEEC_WIRE_INVALID_SECTION_TYPE;
    }

    if (storage.kind != UEEC_STORAGE_MEMORY) {
        storage.file_size = header->section_size;
        storage.file_data_size = header->data_size;
    }

    *result = storage;

    return UEEC_WIRE_OK;
}

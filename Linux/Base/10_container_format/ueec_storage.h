#ifndef UEEC_STORAGE_H
#define UEEC_STORAGE_H

#include "ueec_wire.h"

typedef enum {
    UEEC_STORAGE_HEADER = 0,
    UEEC_STORAGE_FILE,
    UEEC_STORAGE_MEMORY
} ueec_storage_kind;

typedef struct {
    ueec_storage_kind kind;

    uint64_t logical_size;
    uint64_t meaningful_size;
    uint64_t padding_size;

    uint64_t file_size;
    uint64_t file_data_size;

} ueec_section_storage;

ueec_wire_status ueec_get_section_storage(
    const ueec_sh64 *header,
    ueec_section_storage *result
);

#endif

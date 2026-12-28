#ifndef UEEC_EXPORT_LOOKUP_H
#define UEEC_EXPORT_LOOKUP_H

#include "ueec_package_view.h"
#include "ueec_export_decode.h"

typedef enum {
    UEEC_LOOKUP_OK = 0,
    UEEC_LOOKUP_INVALID_ARGUMENT,
    UEEC_LOOKUP_INVALID_NAME,
    UEEC_LOOKUP_NOT_FOUND,
    UEEC_LOOKUP_INVALID_METADATA,
    UEEC_LOOKUP_AMBIGUOUS,
    UEEC_LOOKUP_OUT_OF_MEMORY
} ueec_lookup_status;

typedef struct {
    uint16_t local_section;
    uint32_t global_section;
    uint64_t offset;
    uint16_t section_type;
} ueec_symbol_location;

/*
 * The package view must reference validated metadata.
 *
 * No runtime addresses are calculated.
 * Output remains unchanged on failure.
 */
ueec_lookup_status ueec_export_lookup_name(
    const ueec_package_view *package,
    const uint8_t *name,
    size_t name_length,
    ueec_symbol_location *result
);

#endif

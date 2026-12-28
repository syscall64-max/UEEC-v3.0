#ifndef UEEC_IMPORT_RESOLVE_H
#define UEEC_IMPORT_RESOLVE_H

#include "ueec_registry.h"
#include "ueec_export_lookup.h"
#include "ueec_import16.h"

typedef enum {
    UEEC_RESOLVE_OK = 0,
    UEEC_RESOLVE_INVALID_ARGUMENT,
    UEEC_RESOLVE_INVALID_LIBRARY_NAME,
    UEEC_RESOLVE_LIBRARY_NOT_FOUND,
    UEEC_RESOLVE_INVALID_SYMBOL_NAME,
    UEEC_RESOLVE_SYMBOL_NOT_FOUND,
    UEEC_RESOLVE_UNSUPPORTED_ORDINAL,
    UEEC_RESOLVE_INVALID_IMPORT_KIND,
    UEEC_RESOLVE_INVALID_METADATA,
    UEEC_RESOLVE_AMBIGUOUS_SYMBOL,
    UEEC_RESOLVE_OUT_OF_MEMORY
} ueec_resolve_status;

typedef struct {
    ueec_registry_id library_id;
    ueec_symbol_location symbol;
} ueec_resolved_import;

/*
 * Resolves a symbol without calculating runtime addresses.
 *
 * Import destination validation is handled separately
 * by the existing metadata validator.
 *
 * Output remains unchanged on failure.
 */
ueec_resolve_status ueec_resolve_import_symbol(
    const ueec_registry *registry,
    const uint8_t *library_name,
    size_t library_name_length,
    const ueec_import_record16 *record,
    ueec_resolved_import *result
);

#endif

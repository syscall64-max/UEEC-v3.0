#include "ueec_import_resolve.h"

ueec_resolve_status ueec_resolve_import_symbol(
    const ueec_registry *registry,
    const uint8_t *library_name,
    size_t library_name_length,
    const ueec_import_record16 *record,
    ueec_resolved_import *result
)
{
    if (!registry || !record || !result)
        return UEEC_RESOLVE_INVALID_ARGUMENT;

    if (record->kind == UEEC_IMPORT_BY_ORDINAL)
        return UEEC_RESOLVE_UNSUPPORTED_ORDINAL;

    if (record->kind != UEEC_IMPORT_BY_NAME)
        return UEEC_RESOLVE_INVALID_IMPORT_KIND;

    ueec_registry_id id;

    ueec_registry_status registry_status =
        ueec_registry_find(
            registry,
            library_name,
            library_name_length,
            &id
        );

    switch (registry_status) {

    case UEEC_REGISTRY_OK:
        break;

    case UEEC_REGISTRY_INVALID_NAME:
        return UEEC_RESOLVE_INVALID_LIBRARY_NAME;

    case UEEC_REGISTRY_NOT_FOUND:
        return UEEC_RESOLVE_LIBRARY_NOT_FOUND;

    case UEEC_REGISTRY_INVALID_ARGUMENT:
        return UEEC_RESOLVE_INVALID_ARGUMENT;

    default:
        return UEEC_RESOLVE_INVALID_METADATA;
    }

    const ueec_package_view *package;

    if (ueec_registry_get(
            registry, id, &package
        ) != UEEC_REGISTRY_OK)
        return UEEC_RESOLVE_INVALID_METADATA;

    ueec_symbol_location symbol;

    ueec_lookup_status lookup_status =
        ueec_export_lookup_name(
            package,
            record->name,
            record->name_length,
            &symbol
        );

    switch (lookup_status) {

    case UEEC_LOOKUP_OK:
        break;

    case UEEC_LOOKUP_INVALID_NAME:
        return UEEC_RESOLVE_INVALID_SYMBOL_NAME;

    case UEEC_LOOKUP_NOT_FOUND:
        return UEEC_RESOLVE_SYMBOL_NOT_FOUND;

    case UEEC_LOOKUP_AMBIGUOUS:
        return UEEC_RESOLVE_AMBIGUOUS_SYMBOL;

    case UEEC_LOOKUP_OUT_OF_MEMORY:
        return UEEC_RESOLVE_OUT_OF_MEMORY;

    default:
        return UEEC_RESOLVE_INVALID_METADATA;
    }

    *result = (ueec_resolved_import) {
        .library_id = id,
        .symbol = symbol
    };

    return UEEC_RESOLVE_OK;
}

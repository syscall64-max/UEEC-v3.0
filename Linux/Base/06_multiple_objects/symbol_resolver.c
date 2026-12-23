#include "symbol_resolver.h"

#include <string.h>

ueec_symbol_status ueec_resolve_symbol(
    const ueec_symbol_definition *definitions,
    size_t count,
    const char *name,
    uint64_t *address
)
{
    if (!name || !*name || !address ||
        (!definitions && count != 0))
        return UEEC_SYMBOL_INVALID;

    const ueec_symbol_definition *found = NULL;

    for (size_t i = 0; i < count; ++i) {
        const ueec_symbol_definition *symbol =
            &definitions[i];

        if (!symbol->name || !*symbol->name)
            return UEEC_SYMBOL_INVALID;

        if (strcmp(symbol->name, name) != 0)
            continue;

        if (found)
            return UEEC_SYMBOL_DUPLICATE;

        found = symbol;
    }

    if (!found)
        return UEEC_SYMBOL_NOT_FOUND;

    if (found->section_offset >
        UINT64_MAX - found->section_address)
        return UEEC_SYMBOL_OVERFLOW;

    *address = found->section_address +
               found->section_offset;

    return UEEC_SYMBOL_OK;
}

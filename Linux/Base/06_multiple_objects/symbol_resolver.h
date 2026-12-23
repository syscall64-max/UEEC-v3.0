#ifndef UEEC_SYMBOL_RESOLVER_H
#define UEEC_SYMBOL_RESOLVER_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    const char *name;
    uint64_t section_address;
    uint64_t section_offset;
} ueec_symbol_definition;

typedef enum {
    UEEC_SYMBOL_OK = 0,
    UEEC_SYMBOL_NOT_FOUND,
    UEEC_SYMBOL_DUPLICATE,
    UEEC_SYMBOL_INVALID,
    UEEC_SYMBOL_OVERFLOW
} ueec_symbol_status;

ueec_symbol_status ueec_resolve_symbol(
    const ueec_symbol_definition *definitions,
    size_t count,
    const char *name,
    uint64_t *address
);

#endif

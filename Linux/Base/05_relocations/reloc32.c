#include "reloc32.h"

bool ueec_relocate32(
    uint8_t *code,
    size_t code_size,
    size_t offset,
    uint32_t type,
    uint64_t section_address,
    uint64_t symbol_address,
    int64_t addend
)
{
    if (!code || offset > code_size ||
        code_size - offset < 4)
        return false;

    __int128 p = (__int128)section_address + offset;
    __int128 value = (__int128)symbol_address + addend;

    /* Validate the entire four-byte relocation field. */
    if (p > (__int128)UINT64_MAX - 3)
        return false;

    switch (type) {
    case UEEC_R_X86_64_32:
        if (value < 0 || value > UINT32_MAX)
            return false;
        break;

    case UEEC_R_X86_64_PLT32:
        /* The caller supplies the resolved call target. */
    case UEEC_R_X86_64_PC32:
        value -= p;

        if (value < INT32_MIN || value > INT32_MAX)
            return false;
        break;

    default:
        return false;
    }

    uint32_t encoded = (uint32_t)value;

    for (size_t i = 0; i < 4; ++i)
        code[offset + i] =
            (uint8_t)(encoded >> (i * 8));

    return true;
}

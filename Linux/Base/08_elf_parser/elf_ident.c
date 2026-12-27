#include "elf_ident.h"

#include <elf.h>

ueec_elf_status ueec_elf_parse_ident(
    const uint8_t *data,
    size_t size,
    ueec_elf_ident *result
)
{
    if (!data || !result)
        return UEEC_ELF_INVALID_ARGUMENT;

    if (size < EI_NIDENT)
        return UEEC_ELF_TRUNCATED;

    if (data[EI_MAG0] != ELFMAG0 ||
        data[EI_MAG1] != ELFMAG1 ||
        data[EI_MAG2] != ELFMAG2 ||
        data[EI_MAG3] != ELFMAG3)
        return UEEC_ELF_INVALID_MAGIC;

    if (data[EI_CLASS] != ELFCLASS32 &&
        data[EI_CLASS] != ELFCLASS64)
        return UEEC_ELF_INVALID_CLASS;

    if (data[EI_DATA] != ELFDATA2LSB &&
        data[EI_DATA] != ELFDATA2MSB)
        return UEEC_ELF_INVALID_ENCODING;

    if (data[EI_VERSION] != EV_CURRENT)
        return UEEC_ELF_INVALID_VERSION;

    const ueec_elf_ident ident = {
        .elf_class = data[EI_CLASS],
        .encoding = data[EI_DATA],
        .version = data[EI_VERSION],
        .osabi = data[EI_OSABI],
        .abi_version = data[EI_ABIVERSION]
    };

    *result = ident;

    return UEEC_ELF_OK;
}

const char *ueec_elf_status_string(
    ueec_elf_status status
)
{
    switch (status) {
    case UEEC_ELF_OK:
        return "Success";

    case UEEC_ELF_INVALID_ARGUMENT:
        return "Invalid argument";

    case UEEC_ELF_TRUNCATED:
        return "Truncated ELF identification";

    case UEEC_ELF_INVALID_MAGIC:
        return "Invalid ELF magic";

    case UEEC_ELF_INVALID_CLASS:
        return "Invalid ELF class";

    case UEEC_ELF_INVALID_ENCODING:
        return "Invalid ELF data encoding";

    case UEEC_ELF_INVALID_VERSION:
        return "Invalid ELF version";

    case UEEC_ELF_INVALID_HEADER_SIZE:
        return "Invalid ELF header size";

    case UEEC_ELF_INVALID_SECTION_TABLE:
        return "Invalid ELF section table";

    case UEEC_ELF_INVALID_SECTION_INDEX:
        return "Invalid ELF section index";

    case UEEC_ELF_UNSUPPORTED_EXTENDED_INDEX:
        return "Unsupported extended ELF indexing";

    case UEEC_ELF_INVALID_STRING_TABLE:
        return "Invalid ELF string table";

    case UEEC_ELF_INVALID_STRING_OFFSET:
        return "Invalid ELF string offset";

    case UEEC_ELF_NO_SECTION_NAMES:
        return "ELF section names are unavailable";

    case UEEC_ELF_UNSUPPORTED_COMPRESSED_SECTION:
        return "Compressed ELF section is unsupported";

    case UEEC_ELF_INVALID_SECTION_PAYLOAD:
        return "Invalid ELF section payload";

    case UEEC_ELF_INVALID_SYMBOL_TABLE:
        return "Invalid ELF symbol table";

    case UEEC_ELF_INVALID_SYMBOL_INDEX:
        return "Invalid ELF symbol index";

    case UEEC_ELF_INVALID_SYMBOL_SECTION:
        return "Invalid ELF symbol section index";

    case UEEC_ELF_INVALID_RELOCATION_TABLE:
        return "Invalid ELF relocation table";

    case UEEC_ELF_INVALID_RELOCATION_INDEX:
        return "Invalid ELF relocation index";

    case UEEC_ELF_INVALID_RELOCATION_SYMBOL:
        return "Invalid relocation symbol index";

    case UEEC_ELF_INVALID_RELOCATION_TARGET:
        return "Invalid relocation target section";

    default:
        return "Unknown error";
    }
}

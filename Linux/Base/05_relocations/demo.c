#include "reloc32.h"

#include <stdio.h>

static bool relocate_file(
    const char *input,
    const char *output,
    size_t code_size,
    size_t offset,
    uint32_t type,
    int64_t addend
)
{
    uint8_t code[64];

    if (code_size > sizeof(code))
        return false;

    FILE *file = fopen(input, "rb");

    if (!file)
        return false;

    bool ok = fread(code, 1, code_size, file) == code_size;

    if (ok)
        ok = fgetc(file) == EOF && !ferror(file);

    fclose(file);

    if (!ok)
        return false;

    if (!ueec_relocate32(
            code,
            code_size,
            offset,
            type,
            0x401000,
            0x402000,
            addend))
        return false;

    file = fopen(output, "wb");

    if (!file)
        return false;

    ok = fwrite(code, 1, code_size, file) == code_size;

    if (fclose(file) != 0)
        ok = false;

    if (ok)
        printf("Relocated: %s\n", output);

    return ok;
}

int main(void)
{
    if (!relocate_file(
            "../01_write/write.text.bin",
            "write.absolute.ueec.bin",
            29, 6, UEEC_R_X86_64_32, 0))
        return 1;

    if (!relocate_file(
            "../01_write/write.pie.text.bin",
            "write.relative.ueec.bin",
            31, 8, UEEC_R_X86_64_PC32, -4))
        return 1;

    return 0;
}

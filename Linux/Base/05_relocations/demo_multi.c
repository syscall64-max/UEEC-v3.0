#include "reloc32.h"

#include <stdio.h>

static bool relocate_multiple(
    const char *input,
    const char *output,
    bool pie
)
{
    uint8_t code[64];
    size_t size = pie ? 38 : 36;

    FILE *file = fopen(input, "rb");

    if (!file)
        return false;

    bool ok = fread(code, 1, size, file) == size;

    if (ok)
        ok = fgetc(file) == EOF && !ferror(file);

    fclose(file);

    if (!ok)
        return false;

    const uint64_t base = 0x401000;
    const uint64_t target = 0x402000;

    if (!pie) {
        if (!ueec_relocate32(
                code, size, 0x06,
                UEEC_R_X86_64_32,
                base, target, 0))
            return false;

        if (!ueec_relocate32(
                code, size, 0x11,
                UEEC_R_X86_64_PC32,
                base, target, -5))
            return false;
    } else {
        if (!ueec_relocate32(
                code, size, 0x07,
                UEEC_R_X86_64_PC32,
                base, target, -5))
            return false;

        if (!ueec_relocate32(
                code, size, 0x14,
                UEEC_R_X86_64_PC32,
                base, target, -4))
            return false;
    }

    file = fopen(output, "wb");

    if (!file)
        return false;

    ok = fwrite(code, 1, size, file) == size;

    if (fclose(file) != 0)
        ok = false;

    if (ok)
        printf("Relocated: %s\n", output);

    return ok;
}

int main(void)
{
    if (!relocate_multiple(
            "../02_data/data.text.bin",
            "data.absolute.ueec.bin", false))
        return 1;

    if (!relocate_multiple(
            "../02_data/data.pie.text.bin",
            "data.relative.ueec.bin", true))
        return 1;

    if (!relocate_multiple(
            "../03_bss/bss.text.bin",
            "bss.absolute.ueec.bin", false))
        return 1;

    if (!relocate_multiple(
            "../03_bss/bss.pie.text.bin",
            "bss.relative.ueec.bin", true))
        return 1;

    return 0;
}

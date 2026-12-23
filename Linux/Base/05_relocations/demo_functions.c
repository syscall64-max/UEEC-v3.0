#include "reloc32.h"

#include <stdio.h>

static bool relocate_functions(
    const char *input,
    const char *output,
    bool modular
)
{
    uint8_t code[68];
    size_t size = modular ? 36 : 68;

    FILE *file = fopen(input, "rb");

    if (!file)
        return false;

    bool ok = fread(code, 1, size, file) == size;

    if (ok)
        ok = fgetc(file) == EOF && !ferror(file);

    fclose(file);

    if (!ok)
        return false;

    if (modular) {
        if (!ueec_relocate32(
                code, size, 0x0f,
                UEEC_R_X86_64_PC32,
                0x403000, 0x401000, -4))
            return false;

        if (!ueec_relocate32(
                code, size, 0x17,
                UEEC_R_X86_64_PLT32,
                0x403000, 0x402000, -4))
            return false;
    } else {
        if (!ueec_relocate32(
                code, size, 0x37,
                UEEC_R_X86_64_PLT32,
                0x401000, 0x401010, -4))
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
    if (!relocate_functions(
            "../04_functions/functions.text.bin",
            "functions.monolithic.ueec.bin",
            false))
        return 1;

    if (!relocate_functions(
            "../04_functions/experiment_entry.bin",
            "functions.modular.ueec.bin",
            true))
        return 1;

    return 0;
}

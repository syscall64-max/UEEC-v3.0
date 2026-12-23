#include "symbol_resolver.h"
#include "reloc32.h"

#include <inttypes.h>
#include <stdio.h>

typedef struct {
    const char *symbol;
    size_t offset;
    uint32_t type;
    int64_t addend;
} ueec_relocation_request;

int main(void)
{
    const ueec_symbol_definition definitions[] = {
        {"multiply",         0x403000, 0},
        {"add",              0x401000, 0},
        {"experiment_entry", 0x402000, 0}
    };

    const ueec_relocation_request relocations[] = {
        {"add",      0x0f, UEEC_R_X86_64_PLT32, -4},
        {"multiply", 0x1c, UEEC_R_X86_64_PLT32, -4}
    };

    const size_t symbol_count =
        sizeof(definitions) / sizeof(definitions[0]);

    const size_t relocation_count =
        sizeof(relocations) / sizeof(relocations[0]);

    uint8_t code[41];

    FILE *file = fopen("main.text.bin", "rb");

    if (!file)
        return 1;

    bool ok = fread(code, 1, sizeof(code), file)
              == sizeof(code);

    if (ok)
        ok = fgetc(file) == EOF && !ferror(file);

    if (fclose(file) != 0)
        ok = false;

    if (!ok)
        return 1;

    for (size_t i = 0; i < relocation_count; ++i) {
        const ueec_relocation_request *rel =
            &relocations[i];

        uint64_t address;

        ueec_symbol_status status =
            ueec_resolve_symbol(
                definitions,
                symbol_count,
                rel->symbol,
                &address
            );

        if (status != UEEC_SYMBOL_OK) {
            fprintf(stderr,
                    "Symbol resolution failed: %s\n",
                    rel->symbol);
            return 1;
        }

        printf("Resolved %-12s 0x%08" PRIx64 "\n",
               rel->symbol, address);

        if (!ueec_relocate32(
                code,
                sizeof(code),
                rel->offset,
                rel->type,
                0x402000,
                address,
                rel->addend)) {
            fprintf(stderr,
                    "Relocation failed: %s\n",
                    rel->symbol);
            return 1;
        }

        printf("Relocated offset: 0x%02zx\n",
               rel->offset);
    }

    file = fopen("main.ueec.bin", "wb");

    if (!file)
        return 1;

    ok = fwrite(code, 1, sizeof(code), file)
         == sizeof(code);

    if (fclose(file) != 0)
        ok = false;

    if (!ok)
        return 1;

    printf("Linked machine code: main.ueec.bin\n");

    return 0;
}

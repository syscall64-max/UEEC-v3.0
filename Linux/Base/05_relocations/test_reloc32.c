#include "reloc32.h"

#include <stdio.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-32s %s\n", name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static void check(
    const char *name,
    size_t size,
    size_t offset,
    uint32_t type,
    uint64_t base,
    uint64_t target,
    int64_t addend,
    bool expected,
    uint32_t encoded
)
{
    uint8_t code[8];
    uint8_t reference[8];

    memset(code, 0xAA, sizeof(code));
    memcpy(reference, code, sizeof(code));

    if (expected) {
        reference[offset]     = (uint8_t)encoded;
        reference[offset + 1] = (uint8_t)(encoded >> 8);
        reference[offset + 2] = (uint8_t)(encoded >> 16);
        reference[offset + 3] = (uint8_t)(encoded >> 24);
    }

    bool result = ueec_relocate32(
        code, size, offset,
        type, base, target, addend
    );

    report(
        name,
        result == expected &&
        memcmp(code, reference, sizeof(code)) == 0
    );
}

int main(void)
{
    const uint32_t abs = UEEC_R_X86_64_32;
    const uint32_t pc = UEEC_R_X86_64_PC32;
    const uint32_t plt = UEEC_R_X86_64_PLT32;

    const uint64_t p = UINT64_C(0x100000000);

    /* Absolute relocations. */

    check("ABS zero",
          8, 2, abs, 0, 0, 0, true, 0);

    check("ABS normal",
          8, 2, abs, 0, 0x402000, 0,
          true, 0x00402000);

    check("ABS maximum",
          8, 2, abs, 0, UINT32_MAX, 0,
          true, UINT32_MAX);

    check("ABS overflow",
          8, 2, abs, 0, UINT32_MAX, 1,
          false, 0);

    check("ABS negative",
          8, 2, abs, 0, 0, -1,
          false, 0);

    check("ABS negative addend",
          8, 2, abs, 0, 100, -25,
          true, 75);

    check("ABS wide intermediate",
          8, 2, abs, 0, UINT64_MAX, INT64_MAX,
          false, 0);

    /* PC-relative relocations. */

    check("PC32 zero",
          8, 0, pc, p, p, 0,
          true, 0);

    check("PC32 positive",
          8, 0, pc, p, p + 100, 0,
          true, 100);

    check("PC32 negative",
          8, 0, pc, p, p - 100, 0,
          true, 0xFFFFFF9C);

    check("PC32 maximum",
          8, 0, pc, p, p + INT32_MAX, 0,
          true, 0x7FFFFFFF);

    check("PC32 minimum",
          8, 0, pc, p, p - UINT64_C(0x80000000), 0,
          true, 0x80000000);

    check("PC32 overflow",
          8, 0, pc, p, p + UINT64_C(0x80000000), 0,
          false, 0);

    check("PC32 underflow",
          8, 0, pc, p, p - UINT64_C(0x80000001), 0,
          false, 0);

    check("PC32 offset and addend",
          8, 2, pc, 0x1000, 0x2000, -4,
          true, 0x00000FFA);

    /* Statically resolved PLT32 targets. */

    check("PLT32 monolithic",
          8, 0, plt, 0x401037, 0x401010, -4,
          true, 0xFFFFFFD5);

    check("PLT32 modular",
          8, 0, plt, 0x403017, 0x402000, -4,
          true, 0xFFFFEFE5);

    check("PLT32 maximum",
          8, 0, plt, p, p + INT32_MAX, 0,
          true, 0x7FFFFFFF);

    check("PLT32 minimum",
          8, 0, plt, p, p - UINT64_C(0x80000000), 0,
          true, 0x80000000);

    check("PLT32 overflow",
          8, 0, plt, p, p + UINT64_C(0x80000000), 0,
          false, 0);

    check("PLT32 underflow",
          8, 0, plt, p, p - UINT64_C(0x80000001), 0,
          false, 0);

    /* Buffer and address safety. */

    check("Exact buffer boundary",
          8, 4, abs, 0, 42, 0,
          true, 42);

    check("Insufficient buffer",
          8, 5, abs, 0, 42, 0,
          false, 0);

    check("Offset beyond buffer",
          8, 9, abs, 0, 42, 0,
          false, 0);

    check("Maximum offset",
          8, SIZE_MAX, abs, 0, 42, 0,
          false, 0);

    check("Zero buffer size",
          0, 0, abs, 0, 42, 0,
          false, 0);

    check("Unsupported relocation",
          8, 2, UINT32_MAX, 0, 42, 0,
          false, 0);

    check("Address start overflow",
          8, 2, pc, UINT64_MAX, 0, 0,
          false, 0);

    check("Last valid address range",
          8, 0, pc, UINT64_MAX - 3,
          UINT64_MAX - 3, 0,
          true, 0);

    check("Address end overflow",
          8, 0, pc, UINT64_MAX - 2,
          UINT64_MAX - 2, 0,
          false, 0);

    report("NULL pointer",
           !ueec_relocate32(
               NULL, 8, 0, abs, 0, 42, 0
           ));

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

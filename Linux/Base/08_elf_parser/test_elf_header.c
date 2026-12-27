#include "elf_header.h"

#include <elf.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static void report(
    const char *name,
    bool ok
)
{
    printf("%-40s %s\n", name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static void put_uint(
    uint8_t *data,
    size_t width,
    uint64_t value,
    bool le
)
{
    for (size_t i = 0; i < width; ++i) {
        size_t offset = le ? i : width - 1 - i;

        data[offset] = (uint8_t)(value >> (8 * i));
    }
}

static void check_failure(
    const char *name,
    const uint8_t *data,
    size_t size,
    ueec_elf_status expected
)
{
    ueec_elf_header result;
    unsigned char original[sizeof(result)];

    memset(&result, 0xA5, sizeof(result));
    memcpy(original, &result, sizeof(result));

    ueec_elf_status status =
        ueec_elf_parse_header(data, size, &result);

    report(
        name,
        status == expected &&
        memcmp(original, &result, sizeof(result)) == 0
    );
}

static void check_configuration(
    bool elf64,
    bool le
)
{
    uint8_t data[64] = {
        0x7F, 0x45, 0x4C, 0x46
    };

    char name[100];

    size_t width = elf64 ? 8 : 4;
    size_t size = elf64 ? 64 : 52;
    size_t flags_offset = elf64 ? 48 : 36;
    size_t ehsize_offset = flags_offset + 4;

    uint64_t entry = elf64
        ? UINT64_C(0x1122334455667788)
        : UINT64_C(0x55667788);

    uint64_t phoff = elf64
        ? UINT64_C(0x123456789ABCDEF0)
        : UINT64_C(0x12345678);

    uint64_t shoff = elf64
        ? UINT64_C(0xFEDCBA9876543210)
        : UINT64_C(0x87654321);

    data[EI_CLASS] = elf64
        ? ELFCLASS64 : ELFCLASS32;

    data[EI_DATA] = le
        ? ELFDATA2LSB : ELFDATA2MSB;

    data[EI_VERSION] = EV_CURRENT;
    data[EI_OSABI] = 3;
    data[EI_ABIVERSION] = 7;

    put_uint(data + 16, 2, ET_REL, le);
    put_uint(data + 18, 2, EM_RISCV, le);
    put_uint(data + 20, 4, EV_CURRENT, le);

    put_uint(data + 24, width, entry, le);
    put_uint(data + 24 + width, width, phoff, le);
    put_uint(data + 24 + 2 * width, width, shoff, le);

    put_uint(data + flags_offset, 4, 0x11223344, le);

    put_uint(data + ehsize_offset, 2, size, le);
    put_uint(data + ehsize_offset + 2, 2, 56, le);
    put_uint(data + ehsize_offset + 4, 2, 3, le);
    put_uint(data + ehsize_offset + 6, 2, 64, le);
    put_uint(data + ehsize_offset + 8, 2, 12, le);
    put_uint(data + ehsize_offset + 10, 2, 11, le);

    ueec_elf_header h;

    ueec_elf_status status =
        ueec_elf_parse_header(data, size, &h);

    const char *cls = elf64 ? "ELF64" : "ELF32";
    const char *encoding = le ? "LE" : "BE";

    snprintf(
        name, sizeof(name),
        "%s %s valid header", cls, encoding
    );

    report(
        name,
        status == UEEC_ELF_OK &&
        h.ident.elf_class == data[EI_CLASS] &&
        h.ident.encoding == data[EI_DATA] &&
        h.ident.version == EV_CURRENT &&
        h.ident.osabi == 3 &&
        h.ident.abi_version == 7 &&
        h.type == ET_REL &&
        h.machine == EM_RISCV &&
        h.version == EV_CURRENT &&
        h.entry == entry &&
        h.phoff == phoff &&
        h.shoff == shoff &&
        h.flags == 0x11223344 &&
        h.ehsize == size &&
        h.phentsize == 56 &&
        h.phnum == 3 &&
        h.shentsize == 64 &&
        h.shnum == 12 &&
        h.shstrndx == 11
    );

    for (size_t length = 0; length < size; ++length) {
        snprintf(
            name, sizeof(name),
            "%s %s truncated %zu",
            cls, encoding, length
        );

        check_failure(
            name,
            data,
            length,
            UEEC_ELF_TRUNCATED
        );
    }

    put_uint(data + ehsize_offset, 2, size - 1, le);

    snprintf(
        name, sizeof(name),
        "%s %s invalid header size", cls, encoding
    );

    check_failure(
        name, data, size,
        UEEC_ELF_INVALID_HEADER_SIZE
    );

    put_uint(data + ehsize_offset, 2, size, le);
    put_uint(data + 20, 4, 2, le);

    snprintf(
        name, sizeof(name),
        "%s %s invalid version", cls, encoding
    );

    check_failure(
        name, data, size,
        UEEC_ELF_INVALID_VERSION
    );
}

int main(void)
{
    uint8_t data[64] = {0};

    check_failure(
        "NULL input",
        NULL, sizeof(data),
        UEEC_ELF_INVALID_ARGUMENT
    );

    report(
        "NULL output",
        ueec_elf_parse_header(
            data, sizeof(data), NULL
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    check_configuration(false, true);
    check_configuration(false, false);
    check_configuration(true, true);
    check_configuration(true, false);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

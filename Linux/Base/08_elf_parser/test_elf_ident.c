#include "elf_ident.h"

#include <elf.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static const uint8_t valid[EI_NIDENT] = {
    0x7F, 0x45, 0x4C, 0x46,
    ELFCLASS64,
    ELFDATA2LSB,
    EV_CURRENT,
    0, 0, 0, 0, 0, 0, 0, 0, 0
};

static const ueec_elf_ident sentinel = {
    0xAA, 0xBB, 0xCC, 0xDD, 0xEE
};

static bool equal(
    const ueec_elf_ident *a,
    const ueec_elf_ident *b
)
{
    return
        a->elf_class == b->elf_class &&
        a->encoding == b->encoding &&
        a->version == b->version &&
        a->osabi == b->osabi &&
        a->abi_version == b->abi_version;
}

static void report(
    const char *name,
    bool ok
)
{
    printf("%-38s %s\n", name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static void check(
    const char *name,
    const uint8_t *data,
    size_t size,
    ueec_elf_status expected
)
{
    ueec_elf_ident result = sentinel;

    ueec_elf_status status =
        ueec_elf_parse_ident(
            data, size, &result
        );

    bool ok = status == expected;

    if (expected == UEEC_ELF_OK) {
        const ueec_elf_ident reference = {
            data[EI_CLASS],
            data[EI_DATA],
            data[EI_VERSION],
            data[EI_OSABI],
            data[EI_ABIVERSION]
        };

        ok = ok && equal(&result, &reference);

    } else {
        ok = ok && equal(&result, &sentinel);
    }

    report(name, ok);
}

int main(void)
{
    uint8_t data[EI_NIDENT];
    char name[80];

    /* Invalid arguments. */

    check(
        "NULL input",
        NULL, EI_NIDENT,
        UEEC_ELF_INVALID_ARGUMENT
    );

    report(
        "NULL output",
        ueec_elf_parse_ident(
            valid, sizeof(valid), NULL
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    /* All truncated identification lengths. */

    for (size_t size = 0; size < EI_NIDENT; ++size) {
        snprintf(
            name, sizeof(name),
            "Truncated size %zu", size
        );

        check(
            name, valid, size,
            UEEC_ELF_TRUNCATED
        );
    }

    /* ELF magic corruption. */

    for (size_t i = 0; i < 4; ++i) {
        memcpy(data, valid, sizeof(data));

        data[i] ^= 0xFF;

        snprintf(
            name, sizeof(name),
            "Invalid magic byte %zu", i
        );

        check(
            name, data, sizeof(data),
            UEEC_ELF_INVALID_MAGIC
        );
    }

    /* Invalid class, encoding and version. */

    const uint8_t invalid_values[] = {
        0, 3, 255
    };

    for (size_t i = 0; i < 3; ++i) {
        memcpy(data, valid, sizeof(data));
        data[EI_CLASS] = invalid_values[i];

        snprintf(
            name, sizeof(name),
            "Invalid class %u",
            (unsigned)invalid_values[i]
        );

        check(
            name, data, sizeof(data),
            UEEC_ELF_INVALID_CLASS
        );

        memcpy(data, valid, sizeof(data));
        data[EI_DATA] = invalid_values[i];

        snprintf(
            name, sizeof(name),
            "Invalid encoding %u",
            (unsigned)invalid_values[i]
        );

        check(
            name, data, sizeof(data),
            UEEC_ELF_INVALID_ENCODING
        );

        memcpy(data, valid, sizeof(data));
        data[EI_VERSION] = invalid_values[i];

        snprintf(
            name, sizeof(name),
            "Invalid version %u",
            (unsigned)invalid_values[i]
        );

        check(
            name, data, sizeof(data),
            UEEC_ELF_INVALID_VERSION
        );
    }

    /* Valid identification combinations. */

    for (unsigned cls = 1; cls <= 2; ++cls) {
        for (unsigned enc = 1; enc <= 2; ++enc) {
            memcpy(data, valid, sizeof(data));

            data[EI_CLASS] = (uint8_t)cls;
            data[EI_DATA] = (uint8_t)enc;

            snprintf(
                name, sizeof(name),
                "Valid ELF class=%u encoding=%u",
                cls, enc
            );

            check(
                name, data, sizeof(data),
                UEEC_ELF_OK
            );
        }
    }

    /* Preserve OS/ABI metadata. */

    memcpy(data, valid, sizeof(data));

    data[EI_OSABI] = 3;
    data[EI_ABIVERSION] = 7;

    check(
        "Nonzero OS/ABI metadata",
        data, sizeof(data),
        UEEC_ELF_OK
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

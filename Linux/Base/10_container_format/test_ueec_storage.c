#include "ueec_storage.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-40s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static void test_storage(
    const char *name,
    uint16_t type,
    ueec_storage_kind kind,
    uint64_t section_size,
    uint64_t data_size
)
{
    const ueec_sh64 header = {
        .type = type,
        .section_size = section_size,
        .data_size = data_size
    };

    ueec_section_storage storage;

    bool memory = kind == UEEC_STORAGE_MEMORY;

    report(name,
        ueec_get_section_storage(
            &header, &storage
        ) == UEEC_WIRE_OK &&
        storage.kind == kind &&
        storage.logical_size == section_size &&
        storage.meaningful_size == data_size &&
        storage.padding_size ==
            section_size - data_size &&
        storage.file_size ==
            (memory ? 0 : section_size) &&
        storage.file_data_size ==
            (memory ? 0 : data_size)
    );
}

int main(void)
{
    const struct {
        const char *name;
        uint16_t type;
        ueec_storage_kind kind;
    } cases[] = {
        {"HEADER", UEEC_SECTION_HEADER,
            UEEC_STORAGE_HEADER},

        {"CODE", UEEC_SECTION_CODE,
            UEEC_STORAGE_FILE},

        {"INIT_DATA", UEEC_SECTION_INIT_DATA,
            UEEC_STORAGE_FILE},

        {"UNINIT_DATA", UEEC_SECTION_UNINIT_DATA,
            UEEC_STORAGE_MEMORY},

        {"CONSTANT_DATA", UEEC_SECTION_CONSTANT_DATA,
            UEEC_STORAGE_FILE},

        {"RELOCATION", UEEC_SECTION_RELOCATION,
            UEEC_STORAGE_FILE},

        {"EXPORT", UEEC_SECTION_EXPORT,
            UEEC_STORAGE_FILE},

        {"IMPORT", UEEC_SECTION_IMPORT,
            UEEC_STORAGE_FILE},

        {"DEBUG", UEEC_SECTION_DEBUG,
            UEEC_STORAGE_FILE},

        {"TLS", UEEC_SECTION_TLS,
            UEEC_STORAGE_FILE},

        {"STACK", UEEC_SECTION_STACK,
            UEEC_STORAGE_MEMORY},

        {"HEAP", UEEC_SECTION_HEAP,
            UEEC_STORAGE_MEMORY},

        {"RESOURCE", UEEC_SECTION_RESOURCE,
            UEEC_STORAGE_FILE},

        {"METADATA", UEEC_SECTION_METADATA,
            UEEC_STORAGE_FILE}
    };

    for (size_t i = 0;
         i < sizeof(cases) / sizeof(cases[0]);
         ++i) {

        test_storage(
            cases[i].name,
            cases[i].type,
            cases[i].kind,
            8192,
            5000
        );
    }

    test_storage(
        "Maximum logical size",
        UEEC_SECTION_UNINIT_DATA,
        UEEC_STORAGE_MEMORY,
        UINT64_MAX,
        UINT64_MAX
    );

    test_storage(
        "Maximum file size representation",
        UEEC_SECTION_CODE,
        UEEC_STORAGE_FILE,
        UINT64_MAX,
        UINT64_MAX
    );

    test_storage(
        "Zero length section",
        UEEC_SECTION_INIT_DATA,
        UEEC_STORAGE_FILE,
        0, 0
    );

    ueec_sh64 header = {
        .type = UEEC_SECTION_CODE,
        .section_size = 10,
        .data_size = 11
    };

    ueec_section_storage storage;

    uint8_t original[sizeof(storage)];

    memset(&storage, 0xa5, sizeof(storage));
    memcpy(original, &storage, sizeof(storage));

    report("Invalid size relationship",
        ueec_get_section_storage(
            &header, &storage
        ) == UEEC_WIRE_INVALID_SECTION_SIZE &&
        memcmp(original, &storage,
               sizeof(storage)) == 0
    );

    header.type = UINT16_MAX;
    header.data_size = 10;

    report("Unknown section type",
        ueec_get_section_storage(
            &header, &storage
        ) == UEEC_WIRE_INVALID_SECTION_TYPE &&
        memcmp(original, &storage,
               sizeof(storage)) == 0
    );

    report("NULL header",
        ueec_get_section_storage(
            NULL, &storage
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    report("NULL storage output",
        ueec_get_section_storage(
            &header, NULL
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

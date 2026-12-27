#include "ueec_reader.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-42s %s\n",
           name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static bool read_fixture(
    const char *path,
    uint8_t *data
)
{
    FILE *file = fopen(path, "rb");

    if (!file)
        return false;

    bool ok = fread(data, 1, 72, file) == 72;

    if (fgetc(file) != EOF || ferror(file))
        ok = false;

    if (fclose(file) != 0)
        ok = false;

    return ok;
}

static bool rejected(
    const uint8_t *data,
    size_t size,
    ueec_wire_status expected
)
{
    ueec_reader_view view;

    uint8_t original[sizeof(view)];

    memset(&view, 0xa5, sizeof(view));
    memcpy(original, &view, sizeof(view));

    return ueec_read_container(
        data, size, &view
    ) == expected &&
    memcmp(original, &view, sizeof(view)) == 0;
}

static void test_fixture(
    const char *path,
    uint8_t endian
)
{
    uint8_t data[72];

    if (!read_fixture(path, data)) {
        report("Fixture read", false);
        return;
    }

    ueec_reader_view view;

    ueec_wire_status status =
        ueec_read_container(
            data, sizeof(data), &view
        );

    report("Complete container validation",
        status == UEEC_WIRE_OK
    );

    if (status != UEEC_WIRE_OK)
        return;

    ueec_reader_section section;

    report("HEADER section",
        ueec_read_section(
            &view, 0, &section
        ) == UEEC_WIRE_OK &&
        section.header.type == UEEC_SECTION_HEADER &&
        section.header.data_size == 53 &&
        section.file_offset == 0 &&
        section.storage.file_size == 64 &&
        section.payload == data
    );

    const uint8_t code[] = {0x11, 0x22, 0x33};

    report("CODE section",
        ueec_read_section(
            &view, 1, &section
        ) == UEEC_WIRE_OK &&
        section.header.type == UEEC_SECTION_CODE &&
        section.file_offset == 64 &&
        section.storage.file_size == 8 &&
        section.storage.file_data_size == 3 &&
        section.payload == data + 64 &&
        memcmp(section.payload, code, 3) == 0
    );

    report("UNINIT_DATA section",
        ueec_read_section(
            &view, 2, &section
        ) == UEEC_WIRE_OK &&
        section.header.type == UEEC_SECTION_UNINIT_DATA &&
        section.header.data_size == 1000 &&
        section.header.section_size == 1024 &&
        section.file_offset == 72 &&
        section.storage.file_size == 0 &&
        section.payload == NULL
    );

    report("Invalid section index",
        ueec_read_section(
            &view, 3, &section
        ) == UEEC_WIRE_INVALID_SECTION_INDEX
    );

    for (size_t i = 0; i < sizeof(data); ++i) {

        report("Truncated container prefix",
            rejected(data, i, UEEC_WIRE_TRUNCATED)
        );
    }

    uint8_t invalid[73];

    memcpy(invalid, data, sizeof(data));

    invalid[28] = 1;
    invalid[29] = 1;

    report("Missing HEADER section",
        rejected(
            invalid, 72,
            UEEC_WIRE_INVALID_HEADER_SECTION
        )
    );

    memcpy(invalid, data, sizeof(data));

    invalid[32] = 0;
    invalid[33] = 0;

    report("Invalid HEADER metadata size",
        rejected(
            invalid, 72,
            UEEC_WIRE_INVALID_HEADER_SECTION
        )
    );

    memcpy(invalid, data, sizeof(data));

    invalid[34] = 0;
    invalid[35] = 0;

    report("Duplicate HEADER",
        rejected(
            invalid, 72,
            UEEC_WIRE_INVALID_HEADER_SECTION
        )
    );

    memcpy(invalid, data, sizeof(data));

    invalid[34] = 0xff;
    invalid[35] = 0xff;

    report("Unknown section type",
        rejected(
            invalid, 72,
            UEEC_WIRE_INVALID_SECTION_TYPE
        )
    );

    memcpy(invalid, data, sizeof(data));

    invalid[38] = 0xff;
    invalid[39] = 0xff;

    report("Invalid section size",
        rejected(
            invalid, 72,
            UEEC_WIRE_INVALID_SECTION_SIZE
        )
    );

    memcpy(invalid, data, sizeof(data));

    memcpy(invalid + 16, data + 22, 6);
    memcpy(invalid + 22, data + 16, 6);

    report("Entry is not a CODE section",
        rejected(
            invalid, 72,
            UEEC_WIRE_INVALID_ENTRY
        )
    );

    memcpy(invalid, data, sizeof(data));

    invalid[38] = 0;
    invalid[39] = 0;

    report("Empty entry CODE section",
        rejected(
            invalid, 72,
            UEEC_WIRE_INVALID_ENTRY
        )
    );

    memcpy(invalid, data, sizeof(data));

    invalid[40] =
        endian == UEEC_ENDIAN_LITTLE ? 2 : 0;

    invalid[41] =
        endian == UEEC_ENDIAN_LITTLE ? 0 : 2;

    report("Missing file-backed section payload",
        rejected(
            invalid, 72,
            UEEC_WIRE_TRUNCATED
        )
    );

    memcpy(invalid, data, sizeof(data));
    invalid[53] = 0x55;

    report("Nonzero HEADER padding accepted",
        ueec_read_container(
            invalid, 72, &view
        ) == UEEC_WIRE_OK
    );

    memcpy(invalid, data, sizeof(data));
    invalid[72] = 0;

    report("Unexpected trailing byte",
        rejected(
            invalid, 73,
            UEEC_WIRE_TRAILING_DATA
        )
    );
}

int main(void)
{
    puts("=== Little Endian ===");

    test_fixture(
        "fixture.le.ueec",
        UEEC_ENDIAN_LITTLE
    );

    puts("\n=== Big Endian ===");

    test_fixture(
        "fixture.be.ueec",
        UEEC_ENDIAN_BIG
    );

    ueec_reader_view view;

    report("NULL container input",
        ueec_read_container(
            NULL, 0, &view
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    const uint8_t data[1] = {0};

    report("NULL container output",
        ueec_read_container(
            data, sizeof(data), NULL
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

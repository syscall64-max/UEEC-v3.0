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
    ueec_reader_metadata metadata;

    uint8_t original[sizeof(metadata)];

    memset(&metadata, 0xa5, sizeof(metadata));
    memcpy(original, &metadata, sizeof(metadata));

    return ueec_read_metadata(
        data, size, &metadata
    ) == expected &&
    memcmp(original, &metadata, sizeof(metadata)) == 0;
}

static void test_fixture(
    const char *path,
    uint8_t endian
)
{
    uint8_t data[72];

    if (!read_fixture(path, data)) {
        report("Fixture file read", false);
        return;
    }

    ueec_reader_metadata metadata;

    report("Metadata reconstruction",
        ueec_read_metadata(
            data, sizeof(data), &metadata
        ) == UEEC_WIRE_OK &&
        metadata.header.version == 1 &&
        metadata.header.endian == endian &&
        metadata.header.format == 0 &&
        metadata.header.packages == 1 &&
        metadata.header.names == 1 &&
        metadata.mapping_count == 2 &&
        metadata.section_count == 3 &&
        metadata.name_data_size == 4 &&
        metadata.layout.package_headers_offset == 10 &&
        metadata.layout.package_info_offset == 16 &&
        metadata.layout.section_headers_offset == 28 &&
        metadata.layout.name_lengths_offset == 46 &&
        metadata.layout.package_name_indexes_offset == 47 &&
        metadata.layout.name_data_offset == 49 &&
        metadata.layout.metadata_size == 53
    );

    for (size_t i = 0; i < 53; ++i) {

        report("Truncated metadata prefix",
            rejected(data, i, UEEC_WIRE_TRUNCATED)
        );
    }

    report("Metadata-only input",
        ueec_read_metadata(
            data, 53, &metadata
        ) == UEEC_WIRE_OK
    );

    uint8_t invalid[72];

    memcpy(invalid, data, sizeof(invalid));

    invalid[16] = 0xff;
    invalid[17] = 0xff;

    report("Invalid mapped package",
        rejected(
            invalid, sizeof(invalid),
            UEEC_WIRE_INVALID_MAPPING
        )
    );

    memcpy(invalid, data, sizeof(invalid));
    memset(invalid + 18, 0, 4);

    report("Explicit HEADER mapping",
        rejected(
            invalid, sizeof(invalid),
            UEEC_WIRE_INVALID_MAPPING
        )
    );

    memcpy(invalid, data, sizeof(invalid));
    memset(invalid + 18, 0xff, 4);

    report("Invalid global section index",
        rejected(
            invalid, sizeof(invalid),
            UEEC_WIRE_INVALID_MAPPING
        )
    );

    memcpy(invalid, data, sizeof(invalid));
    invalid[46] = 0;

    report("Invalid name length",
        rejected(
            invalid, sizeof(invalid),
            UEEC_WIRE_INVALID_NAME_LENGTH
        )
    );

    memcpy(invalid, data, sizeof(invalid));

    invalid[47] = 0xff;
    invalid[48] = 0xff;

    report("Invalid package name index",
        rejected(
            invalid, sizeof(invalid),
            UEEC_WIRE_INVALID_NAME_INDEX
        )
    );

    memcpy(invalid, data, sizeof(invalid));
    invalid[46] = 255;

    report("Truncated name bytes",
        rejected(
            invalid, sizeof(invalid),
            UEEC_WIRE_TRUNCATED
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

    ueec_reader_metadata metadata;

    report("NULL reader input",
        ueec_read_metadata(
            NULL, 0, &metadata
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    const uint8_t data[1] = {0};

    report("NULL metadata output",
        ueec_read_metadata(
            data, sizeof(data), NULL
        ) == UEEC_WIRE_INVALID_ARGUMENT
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

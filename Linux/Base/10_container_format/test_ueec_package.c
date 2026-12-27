#include "ueec_wire.h"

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

static bool same_header(
    const ueec_package_hdr *a,
    const ueec_package_hdr *b
)
{
    return
        a->encode        == b->encode &&
        a->kernel_mode   == b->kernel_mode &&
        a->user_mode     == b->user_mode &&
        a->program       == b->program &&
        a->library       == b->library &&
        a->console       == b->console &&
        a->service       == b->service &&
        a->machine_type  == b->machine_type &&
        a->machine       == b->machine &&
        a->system_type   == b->system_type &&
        a->system        == b->system &&
        a->section_count == b->section_count;
}

static void test_value(
    const char *name,
    const ueec_package_hdr *header,
    uint64_t expected
)
{
    for (unsigned endian = 0; endian < 2; ++endian) {

        uint8_t reference[6];
        uint8_t data[6];

        for (size_t i = 0; i < 6; ++i) {
            size_t shift =
                endian == UEEC_ENDIAN_LITTLE
                ? i : 5 - i;

            reference[i] =
                (uint8_t)(expected >> (8 * shift));
        }

        report(name,
            ueec_wire_encode_package(
                data, sizeof(data),
                (uint8_t)endian, header
            ) == UEEC_WIRE_OK &&
            memcmp(data, reference, 6) == 0
        );

        ueec_package_hdr decoded = {0};

        report(name,
            ueec_wire_decode_package(
                reference, sizeof(reference),
                (uint8_t)endian, &decoded
            ) == UEEC_WIRE_OK &&
            same_header(header, &decoded)
        );
    }
}

int main(void)
{
    const ueec_package_hdr zero = {0};

    const ueec_package_hdr maximum = {
        .encode        = 1,
        .kernel_mode   = 1,
        .user_mode     = 1,
        .program       = 1,
        .library       = 1,
        .console       = 1,
        .service       = 1,
        .machine_type  = 255,
        .machine       = 4095,
        .system_type   = 15,
        .system        = 2047,
        .section_count = 63
    };

    const ueec_package_hdr mixed = {
        .encode        = 1,
        .user_mode     = 1,
        .program       = 1,
        .console       = 1,
        .machine_type  = 0xa5,
        .machine       = 0xabc,
        .system_type   = 0xb,
        .system        = 0x345,
        .section_count = 0x2a
    };

    test_value("Zero header",
               &zero, UINT64_C(0));

    test_value("Maximum header",
               &maximum, UINT64_C(0xffffffffffff));

    test_value("Mixed header",
               &mixed, UINT64_C(0xa9a2dd5e52ad));

#define FIELD_TEST(field, value, shift)                  \
    do {                                                 \
        const ueec_package_hdr h = { .field = value };   \
        test_value(#field, &h,                           \
                   (uint64_t)(value) << (shift));        \
    } while (0)

    FIELD_TEST(encode,        1,    0);
    FIELD_TEST(kernel_mode,   1,    1);
    FIELD_TEST(user_mode,     1,    2);
    FIELD_TEST(program,       1,    3);
    FIELD_TEST(library,       1,    4);
    FIELD_TEST(console,       1,    5);
    FIELD_TEST(service,       1,    6);
    FIELD_TEST(machine_type,  255,  7);
    FIELD_TEST(machine,       4095, 15);
    FIELD_TEST(system_type,   15,   27);
    FIELD_TEST(system,        2047, 31);
    FIELD_TEST(section_count, 63,   42);

#undef FIELD_TEST

    uint8_t data[6] = {0};

    ueec_package_hdr decoded = {0};

    for (size_t i = 0; i < sizeof(data); ++i) {

        report("Truncated package encoding",
            ueec_wire_encode_package(
                data, i, UEEC_ENDIAN_LITTLE,
                &maximum
            ) == UEEC_WIRE_TRUNCATED
        );

        report("Truncated package decoding",
            ueec_wire_decode_package(
                data, i, UEEC_ENDIAN_LITTLE,
                &decoded
            ) == UEEC_WIRE_TRUNCATED
        );
    }

    report("Invalid encoding endian",
        ueec_wire_encode_package(
            data, sizeof(data), 2, &maximum
        ) == UEEC_WIRE_INVALID_ENDIAN
    );

    report("Invalid decoding endian",
        ueec_wire_decode_package(
            data, sizeof(data), 2, &decoded
        ) == UEEC_WIRE_INVALID_ENDIAN
    );

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

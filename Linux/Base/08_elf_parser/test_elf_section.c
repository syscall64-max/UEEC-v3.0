#include "elf_section.h"

#include <elf.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-36s %s\n", name, ok ? "PASS" : "FAIL");

    if (ok)
        ++passed;
    else
        ++failed;
}

static void put_uint(
    uint8_t *data,
    size_t width,
    uint64_t value,
    bool little
)
{
    for (size_t i = 0; i < width; ++i) {
        size_t index = little ? i : width - 1 - i;

        data[index] = (uint8_t)(value >> (8 * i));
    }
}

static bool equal_section(
    const ueec_elf_section *a,
    const ueec_elf_section *b
)
{
    return
        a->name == b->name &&
        a->type == b->type &&
        a->flags == b->flags &&
        a->address == b->address &&
        a->offset == b->offset &&
        a->size == b->size &&
        a->link == b->link &&
        a->info == b->info &&
        a->alignment == b->alignment &&
        a->entry_size == b->entry_size;
}

static void expect_error(
    const char *name,
    const uint8_t *data,
    size_t size,
    ueec_elf_status expected
)
{
    ueec_elf_section_table table;
    ueec_elf_section section;

    uint8_t table_before[sizeof(table)];
    uint8_t section_before[sizeof(section)];

    memset(&table, 0xAA, sizeof(table));
    memset(&section, 0xAA, sizeof(section));

    memcpy(table_before, &table, sizeof(table));
    memcpy(section_before, &section, sizeof(section));

    ueec_elf_status a =
        ueec_elf_get_section_table(data, size, &table);

    ueec_elf_status b =
        ueec_elf_parse_section(data, size, 0, &section);

    report(
        name,
        a == expected &&
        b == expected &&
        memcmp(table_before, &table, sizeof(table)) == 0 &&
        memcmp(section_before, &section, sizeof(section)) == 0
    );
}

static void expect_index_error(
    const char *name,
    const uint8_t *data,
    size_t size,
    uint64_t index
)
{
    ueec_elf_section section;
    uint8_t before[sizeof(section)];

    memset(&section, 0xAA, sizeof(section));
    memcpy(before, &section, sizeof(section));

    ueec_elf_status status =
        ueec_elf_parse_section(
            data, size, index, &section
        );

    report(
        name,
        status == UEEC_ELF_INVALID_SECTION_INDEX &&
        memcmp(before, &section, sizeof(section)) == 0
    );
}

static void bad_field(
    const char *name,
    const uint8_t *original,
    size_t size,
    size_t offset,
    size_t width,
    uint64_t value,
    bool little,
    ueec_elf_status expected
)
{
    uint8_t data[192];

    memcpy(data, original, size);

    put_uint(data + offset, width, value, little);

    expect_error(name, data, size, expected);
}

static void test_configuration(bool elf64, bool little)
{
    printf(
        "\n=== ELF%s %s Endian ===\n",
        elf64 ? "64" : "32",
        little ? "Little" : "Big"
    );

    uint8_t original[192] = {0};
    uint8_t data[192];

    const size_t header_size = elf64 ? 64 : 52;
    const size_t section_size = elf64 ? 64 : 40;
    const size_t address_width = elf64 ? 8 : 4;

    const size_t shoff = elf64 ? 40 : 32;
    const size_t ehsize = elf64 ? 52 : 40;
    const size_t shentsize = elf64 ? 58 : 46;
    const size_t shnum = elf64 ? 60 : 48;
    const size_t shstrndx = elf64 ? 62 : 50;

    const size_t size = header_size + 2 * section_size;

    original[EI_MAG0] = ELFMAG0;
    original[EI_MAG1] = ELFMAG1;
    original[EI_MAG2] = ELFMAG2;
    original[EI_MAG3] = ELFMAG3;

    original[EI_CLASS] =
        elf64 ? ELFCLASS64 : ELFCLASS32;

    original[EI_DATA] =
        little ? ELFDATA2LSB : ELFDATA2MSB;

    original[EI_VERSION] = EV_CURRENT;

    put_uint(original + 16, 2, ET_REL, little);

    put_uint(
        original + 18, 2,
        elf64 ? EM_X86_64 : EM_386, little
    );

    put_uint(original + 20, 4, EV_CURRENT, little);

    put_uint(
        original + shoff,
        address_width,
        header_size,
        little
    );

    put_uint(original + ehsize, 2, header_size, little);
    put_uint(original + shentsize, 2, section_size, little);
    put_uint(original + shnum, 2, 2, little);
    put_uint(original + shstrndx, 2, 1, little);

    const ueec_elf_section expected = {
        .name = 17,
        .type = SHT_NOBITS,
        .flags = elf64
            ? UINT64_C(0x1234567800000003)
            : UINT64_C(0x12340003),
        .address = elf64
            ? UINT64_C(0x1122334455667788)
            : UINT64_C(0x11223344),
        .offset = 0x1000,
        .size = elf64
            ? UINT64_C(0x100002000)
            : UINT64_C(0x2000),
        .link = 3,
        .info = 5,
        .alignment = 32,
        .entry_size = 16
    };

    uint8_t *s = original + header_size + section_size;

    put_uint(s + 0, 4, expected.name, little);
    put_uint(s + 4, 4, expected.type, little);

    put_uint(s + 8, address_width, expected.flags, little);

    put_uint(
        s + (elf64 ? 16 : 12),
        address_width, expected.address, little
    );

    put_uint(
        s + (elf64 ? 24 : 16),
        address_width, expected.offset, little
    );

    put_uint(
        s + (elf64 ? 32 : 20),
        address_width, expected.size, little
    );

    put_uint(s + (elf64 ? 40 : 24), 4,
             expected.link, little);

    put_uint(s + (elf64 ? 44 : 28), 4,
             expected.info, little);

    put_uint(s + (elf64 ? 48 : 32), address_width,
             expected.alignment, little);

    put_uint(s + (elf64 ? 56 : 36), address_width,
             expected.entry_size, little);

    ueec_elf_section_table table;
    ueec_elf_section section;

    ueec_elf_status status = ueec_elf_get_section_table(
        original, size, &table
    );

    report(
        "Valid section table",
        status == UEEC_ELF_OK &&
        table.offset == header_size &&
        table.count == 2 &&
        table.entry_size == section_size &&
        table.name_table_index == 1
    );

    const ueec_elf_section zero = {0};

    status = ueec_elf_parse_section(
        original, size, 0, &section
    );

    report(
        "NULL section decoding",
        status == UEEC_ELF_OK &&
        equal_section(&section, &zero)
    );

    status = ueec_elf_parse_section(
        original, size, 1, &section
    );

    report(
        "All section fields decoded",
        status == UEEC_ELF_OK &&
        equal_section(&section, &expected)
    );

    expect_index_error(
        "Index equal to count",
        original, size, 2
    );

    expect_index_error(
        "Maximum section index",
        original, size, UINT64_MAX
    );

    expect_error(
        "Truncated ELF header",
        original, header_size - 1,
        UEEC_ELF_TRUNCATED
    );

    expect_error(
        "Truncated section table",
        original, size - 1,
        UEEC_ELF_INVALID_SECTION_TABLE
    );

    bad_field(
        "Invalid section entry size",
        original, size, shentsize, 2,
        section_size - 1, little,
        UEEC_ELF_INVALID_SECTION_TABLE
    );

    bad_field(
        "Table overlaps ELF header",
        original, size, shoff, address_width,
        header_size - 1, little,
        UEEC_ELF_INVALID_SECTION_TABLE
    );

    bad_field(
        "Table offset beyond file",
        original, size, shoff, address_width,
        size + 1, little,
        UEEC_ELF_INVALID_SECTION_TABLE
    );

    bad_field(
        "Maximum table offset",
        original, size, shoff, address_width,
        elf64 ? UINT64_MAX : UINT32_MAX,
        little,
        UEEC_ELF_INVALID_SECTION_TABLE
    );

    bad_field(
        "Extended section count",
        original, size, shnum, 2,
        0, little,
        UEEC_ELF_UNSUPPORTED_EXTENDED_INDEX
    );

    bad_field(
        "Reserved section count",
        original, size, shnum, 2,
        SHN_LORESERVE, little,
        UEEC_ELF_INVALID_SECTION_TABLE
    );

    bad_field(
        "Extended name table index",
        original, size, shstrndx, 2,
        SHN_XINDEX, little,
        UEEC_ELF_UNSUPPORTED_EXTENDED_INDEX
    );

    bad_field(
        "Name table index out of range",
        original, size, shstrndx, 2,
        2, little,
        UEEC_ELF_INVALID_SECTION_TABLE
    );

    memcpy(data, original, size);

    put_uint(data + shoff, address_width, 0, little);

    expect_error(
        "Missing table with nonzero count",
        data, size,
        UEEC_ELF_INVALID_SECTION_TABLE
    );

    put_uint(data + shnum, 2, 0, little);

    expect_error(
        "Missing table with name index",
        data, size,
        UEEC_ELF_INVALID_SECTION_TABLE
    );

    put_uint(data + shstrndx, 2, 0, little);

    status = ueec_elf_get_section_table(
        data, header_size, &table
    );

    report(
        "Valid absent section table",
        status == UEEC_ELF_OK &&
        table.offset == 0 &&
        table.count == 0 &&
        table.entry_size == 0 &&
        table.name_table_index == 0
    );

    expect_index_error(
        "Index into absent section table",
        data, header_size, 0
    );
}

int main(void)
{
    uint8_t data[64] = {0};

    ueec_elf_section_table table;
    ueec_elf_section section;

    report(
        "NULL table input",
        ueec_elf_get_section_table(
            NULL, 0, &table
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    report(
        "NULL table output",
        ueec_elf_get_section_table(
            data, sizeof(data), NULL
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    report(
        "NULL section input",
        ueec_elf_parse_section(
            NULL, 0, 0, &section
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    report(
        "NULL section output",
        ueec_elf_parse_section(
            data, sizeof(data), 0, NULL
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    test_configuration(false, true);
    test_configuration(false, false);
    test_configuration(true, true);
    test_configuration(true, false);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

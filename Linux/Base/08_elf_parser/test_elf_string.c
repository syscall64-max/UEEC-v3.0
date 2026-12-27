#include "elf_string.h"

#include <elf.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
{
    printf("%-38s %s\n", name, ok ? "PASS" : "FAIL");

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

        data[index] = (uint8_t)(value >> (i * 8));
    }
}

static void check(
    const char *name,
    const uint8_t *data,
    size_t size,
    bool section_name,
    uint64_t index,
    uint64_t offset,
    ueec_elf_status expected,
    const char *value,
    const uint8_t *expected_pointer
)
{
    ueec_elf_string_view view;
    uint8_t before[sizeof(view)];

    memset(&view, 0xAA, sizeof(view));
    memcpy(before, &view, sizeof(view));

    ueec_elf_status status;

    if (section_name) {
        status = ueec_elf_get_section_name(
            data, size, index, &view
        );
    } else {
        status = ueec_elf_get_string(
            data, size, index, offset, &view
        );
    }

    bool ok = status == expected;

    if (ok && expected == UEEC_ELF_OK) {
        ok =
            view.data == (const char *)expected_pointer &&
            view.length == strlen(value) &&
            memcmp(view.data, value, view.length) == 0 &&
            view.data[view.length] == '\0';
    } else if (ok) {
        ok = memcmp(before, &view, sizeof(view)) == 0;
    }

    report(name, ok);
}

static void test_configuration(bool elf64, bool little)
{
    printf(
        "\n=== ELF%s %s Endian ===\n",
        elf64 ? "64" : "32",
        little ? "Little" : "Big"
    );

    uint8_t original[320] = {0};
    uint8_t data[320];

    const uint8_t strings[] = {
        0,
        '.', 't', 'e', 'x', 't', 0,
        '.', 's', 'h', 's', 't', 'r', 't', 'a', 'b', 0,
        'a', 'b', 'c', 0
    };

    const size_t header_size = elf64 ? 64 : 52;
    const size_t section_size = elf64 ? 64 : 40;
    const size_t width = elf64 ? 8 : 4;

    const size_t section_one =
        header_size + section_size;

    const size_t section_two =
        header_size + 2 * section_size;

    const size_t payload =
        header_size + 3 * section_size;

    const size_t size = payload + sizeof(strings);

    const size_t shstrndx = elf64 ? 62 : 50;

    const size_t table_offset =
        section_two + (elf64 ? 24 : 16);

    const size_t table_size =
        section_two + (elf64 ? 32 : 20);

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
        elf64 ? EM_X86_64 : EM_386,
        little
    );

    put_uint(original + 20, 4, EV_CURRENT, little);

    put_uint(
        original + (elf64 ? 40 : 32),
        width, header_size, little
    );

    put_uint(
        original + (elf64 ? 52 : 40),
        2, header_size, little
    );

    put_uint(
        original + (elf64 ? 58 : 46),
        2, section_size, little
    );

    put_uint(
        original + (elf64 ? 60 : 48),
        2, 3, little
    );

    put_uint(original + shstrndx, 2, 2, little);

    put_uint(original + section_one, 4, 1, little);

    put_uint(
        original + section_one + 4,
        4, SHT_PROGBITS, little
    );

    put_uint(original + section_two, 4, 7, little);

    put_uint(
        original + section_two + 4,
        4, SHT_STRTAB, little
    );

    put_uint(
        original + table_offset,
        width, payload, little
    );

    put_uint(
        original + table_size,
        width, sizeof(strings), little
    );

    memcpy(original + payload, strings, sizeof(strings));

    const uint8_t *p = original + payload;

    /* Valid strings and zero-copy views. */

    check("Empty string at offset zero",
          original, size, false, 2, 0,
          UEEC_ELF_OK, "", p);

    check("Ordinary string",
          original, size, false, 2, 1,
          UEEC_ELF_OK, ".text", p + 1);

    check("String suffix",
          original, size, false, 2, 2,
          UEEC_ELF_OK, "text", p + 2);

    check("String table name",
          original, size, false, 2, 7,
          UEEC_ELF_OK, ".shstrtab", p + 7);

    check("Final nonempty string",
          original, size, false, 2, 17,
          UEEC_ELF_OK, "abc", p + 17);

    check("Final empty string",
          original, size, false, 2, 20,
          UEEC_ELF_OK, "", p + 20);

    check("NULL section name",
          original, size, true, 0, 0,
          UEEC_ELF_OK, "", p);

    check("PROGBITS section name",
          original, size, true, 1, 0,
          UEEC_ELF_OK, ".text", p + 1);

    check("STRTAB section name",
          original, size, true, 2, 0,
          UEEC_ELF_OK, ".shstrtab", p + 7);

    /* Invalid indices and offsets. */

    check("Offset equal to table size",
          original, size, false, 2, sizeof(strings),
          UEEC_ELF_INVALID_STRING_OFFSET, NULL, NULL);

    check("Maximum string offset",
          original, size, false, 2, UINT64_MAX,
          UEEC_ELF_INVALID_STRING_OFFSET, NULL, NULL);

    check("Invalid table index",
          original, size, false, 3, 0,
          UEEC_ELF_INVALID_SECTION_INDEX, NULL, NULL);

    check("NULL section used as string table",
          original, size, false, 0, 0,
          UEEC_ELF_INVALID_STRING_TABLE, NULL, NULL);

    check("PROGBITS used as string table",
          original, size, false, 1, 0,
          UEEC_ELF_INVALID_STRING_TABLE, NULL, NULL);

    check("Invalid section name index",
          original, size, true, 3, 0,
          UEEC_ELF_INVALID_SECTION_INDEX, NULL, NULL);

    check("Maximum section name index",
          original, size, true, UINT64_MAX, 0,
          UEEC_ELF_INVALID_SECTION_INDEX, NULL, NULL);

    /* Malformed payloads and metadata. */

    check("Truncated string table",
          original, size - 1, false, 2, 0,
          UEEC_ELF_INVALID_STRING_TABLE, NULL, NULL);

    memcpy(data, original, size);
    data[payload] = 'X';

    check("Missing initial NUL",
          data, size, false, 2, 1,
          UEEC_ELF_INVALID_STRING_TABLE, NULL, NULL);

    memcpy(data, original, size);
    data[size - 1] = 'X';

    check("Missing final NUL",
          data, size, false, 2, 17,
          UEEC_ELF_INVALID_STRING_TABLE, NULL, NULL);

    memcpy(data, original, size);

    put_uint(data + shstrndx, 2, SHN_UNDEF, little);

    check("Missing section name table",
          data, size, true, 1, 0,
          UEEC_ELF_NO_SECTION_NAMES, NULL, NULL);

    memcpy(data, original, size);

    put_uint(
        data + section_one,
        4, sizeof(strings), little
    );

    check("Invalid sh_name offset",
          data, size, true, 1, 0,
          UEEC_ELF_INVALID_STRING_OFFSET, NULL, NULL);

    memcpy(data, original, size);

    put_uint(
        data + section_two + 8,
        width, SHF_COMPRESSED, little
    );

    check("Compressed string table",
          data, size, false, 2, 0,
          UEEC_ELF_UNSUPPORTED_COMPRESSED_SECTION,
          NULL, NULL);

    memcpy(data, original, size);

    put_uint(
        data + table_offset,
        width, size + 1, little
    );

    check("Table offset beyond file",
          data, size, false, 2, 0,
          UEEC_ELF_INVALID_STRING_TABLE, NULL, NULL);

    memcpy(data, original, size);

    put_uint(
        data + table_size,
        width, sizeof(strings) + 1, little
    );

    check("Table size exceeds file",
          data, size, false, 2, 0,
          UEEC_ELF_INVALID_STRING_TABLE, NULL, NULL);

    memcpy(data, original, size);

    put_uint(data + table_size, width, 0, little);

    check("Empty string table",
          data, size, false, 2, 0,
          UEEC_ELF_INVALID_STRING_OFFSET, NULL, NULL);

    memcpy(data, original, size);

    put_uint(
        data + table_offset,
        width,
        elf64 ? UINT64_MAX : UINT32_MAX,
        little
    );

    check("Maximum table offset",
          data, size, false, 2, 0,
          UEEC_ELF_INVALID_STRING_TABLE, NULL, NULL);

    memcpy(data, original, size);

    put_uint(
        data + table_size,
        width,
        elf64 ? UINT64_MAX : UINT32_MAX,
        little
    );

    check("Maximum table size",
          data, size, false, 2, 0,
          UEEC_ELF_INVALID_STRING_TABLE, NULL, NULL);
}

int main(void)
{
    uint8_t data[64] = {0};
    ueec_elf_string_view view;

    report(
        "NULL string input",
        ueec_elf_get_string(
            NULL, 0, 0, 0, &view
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    report(
        "NULL string output",
        ueec_elf_get_string(
            data, sizeof(data), 0, 0, NULL
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    report(
        "NULL section name input",
        ueec_elf_get_section_name(
            NULL, 0, 0, &view
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    report(
        "NULL section name output",
        ueec_elf_get_section_name(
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

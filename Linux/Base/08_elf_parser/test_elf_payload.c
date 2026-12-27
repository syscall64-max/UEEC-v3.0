#include "elf_payload.h"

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

static void set_section(
    uint8_t *section,
    bool elf64,
    bool little,
    uint32_t type,
    uint64_t flags,
    uint64_t offset,
    uint64_t size
)
{
    size_t width = elf64 ? 8 : 4;

    put_uint(section + 4, 4, type, little);

    put_uint(section + 8, width, flags, little);

    put_uint(
        section + (elf64 ? 24 : 16),
        width, offset, little
    );

    put_uint(
        section + (elf64 ? 32 : 20),
        width, size, little
    );
}

static void check(
    const char *name,
    const uint8_t *data,
    size_t size,
    uint64_t index,
    ueec_elf_status expected,
    ueec_elf_payload_kind kind,
    const uint8_t *pointer,
    size_t file_size,
    uint64_t logical_size
)
{
    ueec_elf_payload payload;

    uint8_t before[sizeof(payload)];

    memset(&payload, 0xAA, sizeof(payload));
    memcpy(before, &payload, sizeof(payload));

    ueec_elf_status status =
        ueec_elf_get_section_payload(
            data, size, index, &payload
        );

    bool ok = status == expected;

    if (ok && expected == UEEC_ELF_OK) {
        ok =
            payload.kind == kind &&
            payload.data == pointer &&
            payload.file_size == file_size &&
            payload.logical_size == logical_size;
    } else if (ok) {
        ok = memcmp(
            before, &payload, sizeof(payload)
        ) == 0;
    }

    report(name, ok);
}

static void check_error(
    const char *name,
    const uint8_t *data,
    size_t size,
    uint64_t index,
    ueec_elf_status expected
)
{
    check(
        name, data, size, index, expected,
        UEEC_ELF_PAYLOAD_NONE, NULL, 0, 0
    );
}

static void test_configuration(bool elf64, bool little)
{
    printf(
        "\n=== ELF%s %s Endian ===\n",
        elf64 ? "64" : "32",
        little ? "Little" : "Big"
    );

    uint8_t data[256] = {0};

    const size_t header_size = elf64 ? 64 : 52;
    const size_t section_size = elf64 ? 64 : 40;
    const size_t width = elf64 ? 8 : 4;

    const size_t payload_offset =
        header_size + 2 * section_size;

    const uint8_t bytes[] = {
        0xDE, 0xAD, 0xBE, 0xEF
    };

    const size_t size =
        payload_offset + sizeof(bytes);

    const uint64_t maximum =
        elf64 ? UINT64_MAX : UINT32_MAX;

    data[EI_MAG0] = ELFMAG0;
    data[EI_MAG1] = ELFMAG1;
    data[EI_MAG2] = ELFMAG2;
    data[EI_MAG3] = ELFMAG3;

    data[EI_CLASS] =
        elf64 ? ELFCLASS64 : ELFCLASS32;

    data[EI_DATA] =
        little ? ELFDATA2LSB : ELFDATA2MSB;

    data[EI_VERSION] = EV_CURRENT;

    put_uint(data + 16, 2, ET_REL, little);

    put_uint(
        data + 18, 2,
        elf64 ? EM_X86_64 : EM_386,
        little
    );

    put_uint(data + 20, 4, EV_CURRENT, little);

    put_uint(
        data + (elf64 ? 40 : 32),
        width, header_size, little
    );

    put_uint(
        data + (elf64 ? 52 : 40),
        2, header_size, little
    );

    put_uint(
        data + (elf64 ? 58 : 46),
        2, section_size, little
    );

    put_uint(
        data + (elf64 ? 60 : 48),
        2, 2, little
    );

    uint8_t *section =
        data + header_size + section_size;

    uint8_t *payload = data + payload_offset;

    memcpy(payload, bytes, sizeof(bytes));

    const ueec_elf_payload_kind file =
        UEEC_ELF_PAYLOAD_FILE;

    const ueec_elf_payload_kind zero =
        UEEC_ELF_PAYLOAD_ZERO_FILL;

    const ueec_elf_payload_kind none =
        UEEC_ELF_PAYLOAD_NONE;

    const ueec_elf_status invalid =
        UEEC_ELF_INVALID_SECTION_PAYLOAD;

    /* Valid file-backed payloads. */

    check("NULL section",
          data, size, 0,
          UEEC_ELF_OK, none, NULL, 0, 0);

    set_section(section, elf64, little,
                SHT_PROGBITS, 0,
                payload_offset, 4);

    check("Exact file payload",
          data, size, 1,
          UEEC_ELF_OK, file, payload, 4, 4);

    set_section(section, elf64, little,
                SHT_PROGBITS, 0,
                payload_offset + 1, 3);

    check("Partial file payload",
          data, size, 1,
          UEEC_ELF_OK, file, payload + 1, 3, 3);

    set_section(section, elf64, little,
                SHT_PROGBITS, 0, size, 0);

    check("Empty payload at EOF",
          data, size, 1,
          UEEC_ELF_OK, file, NULL, 0, 0);

    set_section(section, elf64, little,
                SHT_PROGBITS, 0, payload_offset, 0);

    check("Empty payload inside file",
          data, size, 1,
          UEEC_ELF_OK, file, NULL, 0, 0);

    /* Invalid file ranges. */

    set_section(section, elf64, little,
                SHT_PROGBITS, 0, size + 1, 0);

    check_error("Empty payload beyond EOF",
                data, size, 1, invalid);

    set_section(section, elf64, little,
                SHT_PROGBITS, 0, payload_offset, 4);

    check_error("Truncated file payload",
                data, size - 1, 1, invalid);

    set_section(section, elf64, little,
                SHT_PROGBITS, 0, size + 1, 1);

    check_error("Offset beyond file",
                data, size, 1, invalid);

    set_section(section, elf64, little,
                SHT_PROGBITS, 0, maximum, 1);

    check_error("Maximum file offset",
                data, size, 1, invalid);

    set_section(section, elf64, little,
                SHT_PROGBITS, 0,
                payload_offset, maximum);

    check_error("Maximum payload size",
                data, size, 1, invalid);

    set_section(section, elf64, little,
                SHT_PROGBITS, 0, maximum, maximum);

    check_error("Offset and size overflow",
                data, size, 1, invalid);

    /* NOBITS sections. */

    set_section(section, elf64, little,
                SHT_NOBITS, SHF_ALLOC | SHF_WRITE,
                payload_offset, 4096);

    check("NOBITS logical size 4096",
          data, size, 1,
          UEEC_ELF_OK, zero, NULL, 0, 4096);

    set_section(section, elf64, little,
                SHT_NOBITS, 0, payload_offset, 0);

    check("Empty NOBITS payload",
          data, size, 1,
          UEEC_ELF_OK, zero, NULL, 0, 0);

    set_section(section, elf64, little,
                SHT_NOBITS, 0, maximum, maximum);

    check("Maximum NOBITS logical size",
          data, size, 1,
          UEEC_ELF_OK, zero, NULL, 0, maximum);

    set_section(section, elf64, little,
                SHT_NOBITS, 0, size + 1, 32);

    check("NOBITS offset beyond file",
          data, size, 1,
          UEEC_ELF_OK, zero, NULL, 0, 32);

    /* Unsupported compressed sections. */

    set_section(section, elf64, little,
                SHT_PROGBITS, SHF_COMPRESSED,
                payload_offset, 4);

    check_error(
        "Compressed file payload",
        data, size, 1,
        UEEC_ELF_UNSUPPORTED_COMPRESSED_SECTION
    );

    set_section(section, elf64, little,
                SHT_NOBITS, SHF_COMPRESSED,
                payload_offset, 4096);

    check_error(
        "Compressed NOBITS",
        data, size, 1,
        UEEC_ELF_UNSUPPORTED_COMPRESSED_SECTION
    );

    /* Inactive section. */

    set_section(section, elf64, little,
                SHT_NULL, SHF_COMPRESSED,
                maximum, maximum);

    check("Inactive section metadata ignored",
          data, size, 1,
          UEEC_ELF_OK, none, NULL, 0, 0);

    /* Section and header boundaries. */

    check_error(
        "Index equal to section count",
        data, size, 2,
        UEEC_ELF_INVALID_SECTION_INDEX
    );

    check_error(
        "Maximum section index",
        data, size, UINT64_MAX,
        UEEC_ELF_INVALID_SECTION_INDEX
    );

    check_error(
        "Truncated ELF header",
        data, header_size - 1, 1,
        UEEC_ELF_TRUNCATED
    );

    check_error(
        "Truncated section table",
        data, payload_offset - 1, 1,
        UEEC_ELF_INVALID_SECTION_TABLE
    );

    /* Architecture-specific types remain opaque. */

    set_section(section, elf64, little,
                SHT_LOPROC + 5, 0,
                payload_offset, 4);

    check("Opaque processor-specific payload",
          data, size, 1,
          UEEC_ELF_OK, file, payload, 4, 4);
}

int main(void)
{
    uint8_t data[64] = {0};
    ueec_elf_payload payload;

    report(
        "NULL input",
        ueec_elf_get_section_payload(
            NULL, 0, 0, &payload
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    report(
        "NULL output",
        ueec_elf_get_section_payload(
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

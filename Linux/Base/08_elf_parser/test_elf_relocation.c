#include "elf_relocation.h"

#include <elf.h>
#include <stdio.h>
#include <string.h>

static unsigned passed;
static unsigned failed;

static void report(const char *name, bool ok)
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
    bool little
)
{
    for (size_t i = 0; i < width; ++i) {
        size_t index = little ? i : width - 1 - i;

        data[index] = (uint8_t)(value >> (i * 8));
    }
}

static void check_table(
    const char *name,
    const uint8_t *data,
    size_t size,
    uint64_t count,
    uint64_t entry_size,
    uint64_t target,
    bool has_addend
)
{
    ueec_elf_relocation_table table;

    ueec_elf_status status =
        ueec_elf_get_relocation_table(
            data, size, 4, &table
        );

    report(
        name,
        status == UEEC_ELF_OK &&
        table.section_index == 4 &&
        table.symbol_table_index == 2 &&
        table.target_section_index == target &&
        table.count == count &&
        table.entry_size == entry_size &&
        table.has_addend == has_addend
    );
}

static void check_record(
    const char *name,
    const uint8_t *data,
    size_t size,
    uint64_t index,
    const ueec_elf_relocation *expected
)
{
    ueec_elf_relocation record;

    ueec_elf_status status =
        ueec_elf_parse_relocation(
            data, size, 4, index, &record
        );

    report(
        name,
        status == UEEC_ELF_OK &&
        record.offset == expected->offset &&
        record.info == expected->info &&
        record.symbol_index == expected->symbol_index &&
        record.type == expected->type &&
        record.has_addend == expected->has_addend &&
        record.addend == expected->addend
    );
}

static void table_error(
    const char *name,
    const uint8_t *data,
    size_t size,
    uint64_t index,
    ueec_elf_status expected
)
{
    ueec_elf_relocation_table table;
    ueec_elf_relocation record;

    uint8_t table_before[sizeof(table)];
    uint8_t record_before[sizeof(record)];

    memset(&table, 0xAA, sizeof(table));
    memset(&record, 0xAA, sizeof(record));

    memcpy(table_before, &table, sizeof(table));
    memcpy(record_before, &record, sizeof(record));

    ueec_elf_status a = ueec_elf_get_relocation_table(
        data, size, index, &table
    );

    ueec_elf_status b = ueec_elf_parse_relocation(
        data, size, index, 0, &record
    );

    report(
        name,
        a == expected &&
        b == expected &&
        memcmp(table_before, &table, sizeof(table)) == 0 &&
        memcmp(record_before, &record, sizeof(record)) == 0
    );
}

static void record_error(
    const char *name,
    const uint8_t *data,
    size_t size,
    uint64_t index,
    ueec_elf_status expected
)
{
    ueec_elf_relocation record;

    uint8_t before[sizeof(record)];

    memset(&record, 0xAA, sizeof(record));
    memcpy(before, &record, sizeof(record));

    ueec_elf_status status =
        ueec_elf_parse_relocation(
            data, size, 4, index, &record
        );

    report(
        name,
        status == expected &&
        memcmp(before, &record, sizeof(record)) == 0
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
    uint8_t data[640];

    memcpy(data, original, size);

    put_uint(data + offset, width, value, little);

    table_error(name, data, size, 4, expected);
}

static void test_configuration(
    bool elf64,
    bool little,
    bool rela
)
{
    printf(
        "\n=== ELF%s %s Endian %s ===\n",
        elf64 ? "64" : "32",
        little ? "Little" : "Big",
        rela ? "RELA" : "REL"
    );

    uint8_t original[640] = {0};
    uint8_t data[640];

    const size_t header_size = elf64 ? 64 : 52;
    const size_t section_size = elf64 ? 64 : 40;
    const size_t symbol_size = elf64 ? 24 : 16;
    const size_t width = elf64 ? 8 : 4;

    const size_t entry_size =
        width * (rela ? 3 : 2);

    const size_t text_section =
        header_size + section_size;

    const size_t symbol_section =
        header_size + 2 * section_size;

    const size_t string_section =
        header_size + 3 * section_size;

    const size_t reloc_section =
        header_size + 4 * section_size;

    const size_t target_offset =
        header_size + 5 * section_size;

    const size_t symbols_offset =
        target_offset + 4;

    const size_t strings_offset =
        symbols_offset + 2 * symbol_size;

    const size_t reloc_offset =
        strings_offset + 3;

    const size_t size =
        reloc_offset + 2 * entry_size;

    const size_t off_field = elf64 ? 24 : 16;
    const size_t size_field = elf64 ? 32 : 20;
    const size_t link_field = elf64 ? 40 : 24;
    const size_t info_field = elf64 ? 44 : 28;
    const size_t entsize_field = elf64 ? 56 : 36;

    const uint64_t maximum =
        elf64 ? UINT64_MAX : UINT32_MAX;

    const uint32_t maximum_type =
        elf64 ? UINT32_MAX : UINT8_MAX;

    const uint32_t maximum_symbol =
        elf64 ? UINT32_MAX : UINT32_C(0xFFFFFF);

    const unsigned shift = elf64 ? 32 : 8;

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
        2, 5, little
    );

    /* Target section. */

    uint8_t *text = original + text_section;

    put_uint(text + 4, 4, SHT_PROGBITS, little);

    put_uint(text + off_field,
             width, target_offset, little);

    put_uint(text + size_field, width, 4, little);

    /* Symbol table containing two entries. */

    uint8_t *symtab = original + symbol_section;

    put_uint(symtab + 4, 4, SHT_SYMTAB, little);

    put_uint(symtab + off_field,
             width, symbols_offset, little);

    put_uint(symtab + size_field,
             width, 2 * symbol_size, little);

    put_uint(symtab + link_field, 4, 3, little);
    put_uint(symtab + info_field, 4, 1, little);

    put_uint(symtab + entsize_field,
             width, symbol_size, little);

    uint8_t *symbol =
        original + symbols_offset + symbol_size;

    put_uint(symbol, 4, 1, little);

    symbol[elf64 ? 4 : 12] =
        ELF64_ST_INFO(STB_GLOBAL, STT_OBJECT);

    put_uint(
        symbol + (elf64 ? 6 : 14),
        2, 1, little
    );

    /* Linked string table: NUL, x, NUL. */

    uint8_t *strtab = original + string_section;

    put_uint(strtab + 4, 4, SHT_STRTAB, little);

    put_uint(strtab + off_field,
             width, strings_offset, little);

    put_uint(strtab + size_field, width, 3, little);

    original[strings_offset + 1] = 'x';

    /* REL or RELA table. */

    uint8_t *reloc = original + reloc_section;

    put_uint(
        reloc + 4, 4,
        rela ? SHT_RELA : SHT_REL, little
    );

    put_uint(reloc + off_field,
             width, reloc_offset, little);

    put_uint(reloc + size_field,
             width, 2 * entry_size, little);

    put_uint(reloc + link_field, 4, 2, little);
    put_uint(reloc + info_field, 4, 1, little);

    put_uint(reloc + entsize_field,
             width, entry_size, little);

    const ueec_elf_relocation expected = {
        .offset = maximum,
        .info = (UINT64_C(1) << shift) | maximum_type,
        .symbol_index = 1,
        .type = maximum_type,
        .has_addend = rela,
        .addend = rela ? -4 : 0
    };

    put_uint(
        original + reloc_offset,
        width, expected.offset, little
    );

    put_uint(
        original + reloc_offset + width,
        width, expected.info, little
    );

    if (rela) {
        put_uint(
            original + reloc_offset + 2 * width,
            width, (uint64_t)expected.addend, little
        );
    }

    const ueec_elf_relocation zero_record = {
        .has_addend = rela
    };

    check_table(
        "Valid relocation table",
        original, size, 2, entry_size, 1, rela
    );

    check_record(
        "Maximum offset and raw type",
        original, size, 0, &expected
    );

    check_record(
        "Zero symbol index",
        original, size, 1, &zero_record
    );

    record_error(
        "Index equal to relocation count",
        original, size, 2,
        UEEC_ELF_INVALID_RELOCATION_INDEX
    );

    record_error(
        "Maximum relocation index",
        original, size, UINT64_MAX,
        UEEC_ELF_INVALID_RELOCATION_INDEX
    );

    memcpy(data, original, size);

    put_uint(
        data + reloc_offset + width,
        width, UINT64_C(2) << shift, little
    );

    record_error(
        "Symbol index equal to count",
        data, size, 0,
        UEEC_ELF_INVALID_RELOCATION_SYMBOL
    );

    put_uint(
        data + reloc_offset + width,
        width, (uint64_t)maximum_symbol << shift,
        little
    );

    record_error(
        "Maximum relocation symbol index",
        data, size, 0,
        UEEC_ELF_INVALID_RELOCATION_SYMBOL
    );

    table_error(
        "Invalid relocation table index",
        original, size, 5,
        UEEC_ELF_INVALID_SECTION_INDEX
    );

    const ueec_elf_status invalid =
        UEEC_ELF_INVALID_RELOCATION_TABLE;

    bad_field(
        "Incorrect relocation section type",
        original, size, reloc_section + 4,
        4, SHT_PROGBITS, little, invalid
    );

    bad_field(
        "Incorrect relocation entry size",
        original, size, reloc_section + entsize_field,
        width, entry_size - 1, little, invalid
    );

    bad_field(
        "Nonintegral relocation count",
        original, size, reloc_section + size_field,
        width, 2 * entry_size - 1, little, invalid
    );

    bad_field(
        "Missing linked symbol table",
        original, size, reloc_section + link_field,
        4, 0, little, invalid
    );

    bad_field(
        "Linked table index beyond count",
        original, size, reloc_section + link_field,
        4, 5, little, invalid
    );

    bad_field(
        "Incorrect linked table type",
        original, size, reloc_section + link_field,
        4, 1, little,
        UEEC_ELF_INVALID_SYMBOL_TABLE
    );

    bad_field(
        "Missing ET_REL target section",
        original, size, reloc_section + info_field,
        4, 0, little,
        UEEC_ELF_INVALID_RELOCATION_TARGET
    );

    bad_field(
        "Target section index beyond count",
        original, size, reloc_section + info_field,
        4, 5, little,
        UEEC_ELF_INVALID_RELOCATION_TARGET
    );

    memcpy(data, original, size);

    put_uint(data + 16, 2, ET_EXEC, little);

    put_uint(
        data + reloc_section + info_field,
        4, 0, little
    );

    check_table(
        "ET_EXEC unspecified target",
        data, size, 2, entry_size, 0, rela
    );

    bad_field(
        "Compressed relocation table",
        original, size, reloc_section + 8,
        width, SHF_COMPRESSED, little,
        UEEC_ELF_UNSUPPORTED_COMPRESSED_SECTION
    );

    bad_field(
        "Relocation offset beyond file",
        original, size, reloc_section + off_field,
        width, size + 1, little,
        UEEC_ELF_INVALID_SECTION_PAYLOAD
    );

    table_error(
        "Truncated relocation payload",
        original, size - 1, 4,
        UEEC_ELF_INVALID_SECTION_PAYLOAD
    );

    table_error(
        "Truncated section table",
        original, target_offset - 1, 4,
        UEEC_ELF_INVALID_SECTION_TABLE
    );

    table_error(
        "Truncated ELF header",
        original, header_size - 1, 4,
        UEEC_ELF_TRUNCATED
    );

    memcpy(data, original, size);

    put_uint(
        data + reloc_section + size_field,
        width, 0, little
    );

    put_uint(
        data + reloc_section + off_field,
        width, size, little
    );

    check_table(
        "Empty relocation table at EOF",
        data, size, 0, entry_size, 1, rela
    );

    record_error(
        "Index into empty relocation table",
        data, size, 0,
        UEEC_ELF_INVALID_RELOCATION_INDEX
    );

    bad_field(
        "Maximum integral table size",
        original, size, reloc_section + size_field,
        width, maximum - maximum % entry_size,
        little,
        UEEC_ELF_INVALID_SECTION_PAYLOAD
    );

    /* Signed addend boundaries. */

    if (rela) {
        const int64_t addends[] = {
            elf64 ? INT64_MIN : INT32_MIN,
            elf64 ? INT64_MAX : INT32_MAX,
            -1,
            1,
            0
        };

        const char *labels[] = {
            "Minimum signed addend",
            "Maximum signed addend",
            "Negative one addend",
            "Positive one addend",
            "Zero explicit addend"
        };

        for (size_t i = 0; i < 5; ++i) {
            memcpy(data, original, size);

            ueec_elf_relocation changed = expected;
            changed.addend = addends[i];

            put_uint(
                data + reloc_offset + 2 * width,
                width, (uint64_t)addends[i],
                little
            );

            check_record(
                labels[i], data, size, 0, &changed
            );
        }
    }
}

int main(void)
{
    uint8_t data[64] = {0};

    ueec_elf_relocation_table table;
    ueec_elf_relocation record;

    report(
        "NULL relocation table input",
        ueec_elf_get_relocation_table(
            NULL, 0, 0, &table
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    report(
        "NULL relocation table output",
        ueec_elf_get_relocation_table(
            data, sizeof(data), 0, NULL
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    report(
        "NULL relocation input",
        ueec_elf_parse_relocation(
            NULL, 0, 0, 0, &record
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    report(
        "NULL relocation output",
        ueec_elf_parse_relocation(
            data, sizeof(data), 0, 0, NULL
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    for (unsigned cls = 0; cls < 2; ++cls)
        for (unsigned enc = 0; enc < 2; ++enc)
            for (unsigned format = 0; format < 2; ++format)
                test_configuration(cls, enc, format);

    printf("\nPassed: %u\n", passed);
    printf("Failed: %u\n", failed);
    printf("Total:  %u\n", passed + failed);

    return failed ? 1 : 0;
}

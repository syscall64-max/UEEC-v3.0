#include "elf_symbol.h"

#include <elf.h>
#include <stdbool.h>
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
        size_t position = little ? i : width - 1 - i;

        data[position] =
            (uint8_t)(value >> (i * 8));
    }
}

static void put_symbol(
    uint8_t *data,
    bool elf64,
    bool little,
    const ueec_elf_symbol *symbol
)
{
    put_uint(data, 4, symbol->name, little);

    if (elf64) {
        data[4] = symbol->info;
        data[5] = symbol->other;

        put_uint(data + 6, 2,
                 symbol->section_index, little);

        put_uint(data + 8, 8, symbol->value, little);
        put_uint(data + 16, 8, symbol->size, little);
    } else {
        put_uint(data + 4, 4, symbol->value, little);
        put_uint(data + 8, 4, symbol->size, little);

        data[12] = symbol->info;
        data[13] = symbol->other;

        put_uint(data + 14, 2,
                 symbol->section_index, little);
    }
}

static bool equal_symbol(
    const ueec_elf_symbol *a,
    const ueec_elf_symbol *b
)
{
    return
        a->name == b->name &&
        a->info == b->info &&
        a->other == b->other &&
        a->section_index == b->section_index &&
        a->value == b->value &&
        a->size == b->size;
}

static void check_table(
    const char *name,
    const uint8_t *data,
    size_t size,
    uint64_t entry_size
)
{
    ueec_elf_symbol_table table;

    ueec_elf_status status =
        ueec_elf_get_symbol_table(
            data, size, 2, &table
        );

    report(
        name,
        status == UEEC_ELF_OK &&
        table.section_index == 2 &&
        table.string_table_index == 3 &&
        table.count == 3 &&
        table.entry_size == entry_size &&
        table.first_nonlocal == 1
    );
}

static void check_symbol(
    const char *name,
    const uint8_t *data,
    size_t size,
    uint64_t index,
    const ueec_elf_symbol *expected
)
{
    ueec_elf_symbol symbol;

    ueec_elf_status status =
        ueec_elf_parse_symbol(
            data, size, 2, index, &symbol
        );

    report(
        name,
        status == UEEC_ELF_OK &&
        equal_symbol(&symbol, expected)
    );
}

static void check_name(
    const char *name,
    const uint8_t *data,
    size_t size,
    uint64_t index,
    const char *expected,
    const uint8_t *pointer
)
{
    ueec_elf_string_view view;

    ueec_elf_status status =
        ueec_elf_get_symbol_name(
            data, size, 2, index, &view
        );

    report(
        name,
        status == UEEC_ELF_OK &&
        view.data == (const char *)pointer &&
        view.length == strlen(expected) &&
        memcmp(view.data, expected, view.length) == 0 &&
        view.data[view.length] == '\0'
    );
}

static void table_error(
    const char *name,
    const uint8_t *data,
    size_t size,
    uint64_t table_index,
    ueec_elf_status expected
)
{
    ueec_elf_symbol_table table;
    ueec_elf_symbol symbol;
    ueec_elf_string_view view;

    uint8_t table_before[sizeof(table)];
    uint8_t symbol_before[sizeof(symbol)];
    uint8_t view_before[sizeof(view)];

    memset(&table, 0xAA, sizeof(table));
    memset(&symbol, 0xAA, sizeof(symbol));
    memset(&view, 0xAA, sizeof(view));

    memcpy(table_before, &table, sizeof(table));
    memcpy(symbol_before, &symbol, sizeof(symbol));
    memcpy(view_before, &view, sizeof(view));

    ueec_elf_status a = ueec_elf_get_symbol_table(
        data, size, table_index, &table
    );

    ueec_elf_status b = ueec_elf_parse_symbol(
        data, size, table_index, 0, &symbol
    );

    ueec_elf_status c = ueec_elf_get_symbol_name(
        data, size, table_index, 0, &view
    );

    report(
        name,
        a == expected &&
        b == expected &&
        c == expected &&
        memcmp(table_before, &table, sizeof(table)) == 0 &&
        memcmp(symbol_before, &symbol, sizeof(symbol)) == 0 &&
        memcmp(view_before, &view, sizeof(view)) == 0
    );
}

static void symbol_error(
    const char *name,
    const uint8_t *data,
    size_t size,
    uint64_t index,
    ueec_elf_status expected
)
{
    ueec_elf_symbol symbol;
    ueec_elf_string_view view;

    uint8_t symbol_before[sizeof(symbol)];
    uint8_t view_before[sizeof(view)];

    memset(&symbol, 0xAA, sizeof(symbol));
    memset(&view, 0xAA, sizeof(view));

    memcpy(symbol_before, &symbol, sizeof(symbol));
    memcpy(view_before, &view, sizeof(view));

    ueec_elf_status a = ueec_elf_parse_symbol(
        data, size, 2, index, &symbol
    );

    ueec_elf_status b = ueec_elf_get_symbol_name(
        data, size, 2, index, &view
    );

    report(
        name,
        a == expected &&
        b == expected &&
        memcmp(symbol_before, &symbol, sizeof(symbol)) == 0 &&
        memcmp(view_before, &view, sizeof(view)) == 0
    );
}

static void name_error(
    const char *name,
    const uint8_t *data,
    size_t size,
    uint64_t index,
    ueec_elf_status expected
)
{
    ueec_elf_string_view view;
    uint8_t before[sizeof(view)];

    memset(&view, 0xAA, sizeof(view));
    memcpy(before, &view, sizeof(view));

    ueec_elf_status status =
        ueec_elf_get_symbol_name(
            data, size, 2, index, &view
        );

    report(
        name,
        status == expected &&
        memcmp(before, &view, sizeof(view)) == 0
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
    uint8_t data[512];

    memcpy(data, original, size);
    put_uint(data + offset, width, value, little);

    table_error(name, data, size, 2, expected);
}

static void test_configuration(bool elf64, bool little)
{
    printf(
        "\n=== ELF%s %s Endian ===\n",
        elf64 ? "64" : "32",
        little ? "Little" : "Big"
    );

    uint8_t original[512] = {0};
    uint8_t data[512];

    const uint8_t strings[] = {
        0, 'f', 'o', 'o', 0, 'b', 'a', 'r', 0
    };

    const size_t header_size = elf64 ? 64 : 52;
    const size_t section_size = elf64 ? 64 : 40;
    const size_t entry_size = elf64 ? 24 : 16;
    const size_t width = elf64 ? 8 : 4;

    const size_t text_section =
        header_size + section_size;

    const size_t symbol_section =
        header_size + 2 * section_size;

    const size_t string_section =
        header_size + 3 * section_size;

    const size_t symbols_offset =
        header_size + 4 * section_size;

    const size_t strings_offset =
        symbols_offset + 3 * entry_size;

    const size_t size =
        strings_offset + sizeof(strings);

    const size_t off_field = elf64 ? 24 : 16;
    const size_t size_field = elf64 ? 32 : 20;
    const size_t link_field = elf64 ? 40 : 24;
    const size_t info_field = elf64 ? 44 : 28;
    const size_t entsize_field = elf64 ? 56 : 36;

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
        2, 4, little
    );

    put_uint(
        original + text_section + 4,
        4, SHT_PROGBITS, little
    );

    uint8_t *symtab = original + symbol_section;

    put_uint(symtab + 4, 4, SHT_SYMTAB, little);

    put_uint(symtab + off_field,
             width, symbols_offset, little);

    put_uint(symtab + size_field,
             width, 3 * entry_size, little);

    put_uint(symtab + link_field, 4, 3, little);
    put_uint(symtab + info_field, 4, 1, little);

    put_uint(symtab + entsize_field,
             width, entry_size, little);

    uint8_t *strtab = original + string_section;

    put_uint(strtab + 4, 4, SHT_STRTAB, little);

    put_uint(strtab + off_field,
             width, strings_offset, little);

    put_uint(strtab + size_field,
             width, sizeof(strings), little);

    memcpy(
        original + strings_offset,
        strings,
        sizeof(strings)
    );

    const ueec_elf_symbol zero = {0};

    const ueec_elf_symbol defined = {
        .name = 1,
        .info = ELF64_ST_INFO(STB_GLOBAL, STT_FUNC),
        .other = 0xA2,
        .section_index = 1,
        .value = elf64
            ? UINT64_C(0x1122334455667788)
            : UINT64_C(0x11223344),
        .size = elf64
            ? UINT64_C(0x100000005)
            : UINT64_C(0x10000005)
    };

    const ueec_elf_symbol undefined = {
        .name = 5,
        .info = ELF64_ST_INFO(STB_WEAK, STT_OBJECT),
        .other = STV_DEFAULT,
        .section_index = SHN_UNDEF,
        .value = 0,
        .size = 0
    };

    put_symbol(
        original + symbols_offset + entry_size,
        elf64, little, &defined
    );

    put_symbol(
        original + symbols_offset + 2 * entry_size,
        elf64, little, &undefined
    );

    const uint8_t *p = original + strings_offset;

    check_table("Valid symbol table",
                original, size, entry_size);

    check_symbol("NULL symbol",
                 original, size, 0, &zero);

    check_symbol("All defined symbol fields",
                 original, size, 1, &defined);

    check_symbol("Undefined weak symbol",
                 original, size, 2, &undefined);

    check_name("Empty symbol name",
               original, size, 0, "", p);

    check_name("Defined symbol name",
               original, size, 1, "foo", p + 1);

    check_name("Undefined symbol name",
               original, size, 2, "bar", p + 5);

    memcpy(data, original, size);

    put_uint(data + symbols_offset + entry_size,
             4, 2, little);

    check_name("Symbol name suffix",
               data, size, 1, "oo",
               data + strings_offset + 2);

    memcpy(data, original, size);

    put_uint(data + symbol_section + 4,
             4, SHT_DYNSYM, little);

    check_table("DYNSYM structural decoding",
                data, size, entry_size);

    ueec_elf_symbol changed = defined;

    memcpy(data, original, size);
    changed.section_index = SHN_ABS;

    put_symbol(
        data + symbols_offset + entry_size,
        elf64, little, &changed
    );

    check_symbol("Absolute symbol",
                 data, size, 1, &changed);

    changed.section_index = SHN_COMMON;

    put_symbol(
        data + symbols_offset + entry_size,
        elf64, little, &changed
    );

    check_symbol("Common symbol",
                 data, size, 1, &changed);

    symbol_error(
        "Index equal to symbol count",
        original, size, 3,
        UEEC_ELF_INVALID_SYMBOL_INDEX
    );

    symbol_error(
        "Maximum symbol index",
        original, size, UINT64_MAX,
        UEEC_ELF_INVALID_SYMBOL_INDEX
    );

    changed.section_index = 4;

    put_symbol(
        data + symbols_offset + entry_size,
        elf64, little, &changed
    );

    symbol_error(
        "Invalid symbol section index",
        data, size, 1,
        UEEC_ELF_INVALID_SYMBOL_SECTION
    );

    changed.section_index = SHN_XINDEX;

    put_symbol(
        data + symbols_offset + entry_size,
        elf64, little, &changed
    );

    symbol_error(
        "Extended symbol section index",
        data, size, 1,
        UEEC_ELF_UNSUPPORTED_EXTENDED_INDEX
    );

    changed = defined;
    changed.name = sizeof(strings);

    put_symbol(
        data + symbols_offset + entry_size,
        elf64, little, &changed
    );

    check_symbol(
        "Raw invalid name offset retained",
        data, size, 1, &changed
    );

    name_error(
        "Invalid symbol name offset",
        data, size, 1,
        UEEC_ELF_INVALID_STRING_OFFSET
    );

    table_error(
        "Invalid symbol table index",
        original, size, 4,
        UEEC_ELF_INVALID_SECTION_INDEX
    );

    const ueec_elf_status invalid =
        UEEC_ELF_INVALID_SYMBOL_TABLE;

    bad_field(
        "Incorrect symbol table type",
        original, size, symbol_section + 4,
        4, SHT_PROGBITS, little, invalid
    );

    bad_field(
        "Incorrect symbol entry size",
        original, size, symbol_section + entsize_field,
        width, entry_size - 1, little, invalid
    );

    bad_field(
        "Empty symbol table",
        original, size, symbol_section + size_field,
        width, 0, little, invalid
    );

    bad_field(
        "Nonintegral symbol entry count",
        original, size, symbol_section + size_field,
        width, 3 * entry_size - 1, little, invalid
    );

    bad_field(
        "Invalid first nonlocal zero",
        original, size, symbol_section + info_field,
        4, 0, little, invalid
    );

    bad_field(
        "First nonlocal exceeds count",
        original, size, symbol_section + info_field,
        4, 4, little, invalid
    );

    bad_field(
        "Missing linked string table",
        original, size, symbol_section + link_field,
        4, 0, little, invalid
    );

    bad_field(
        "Invalid linked string table index",
        original, size, symbol_section + link_field,
        4, 4, little, invalid
    );

    bad_field(
        "Incorrect linked table type",
        original, size, string_section + 4,
        4, SHT_PROGBITS, little,
        UEEC_ELF_INVALID_STRING_TABLE
    );

    bad_field(
        "Empty linked string table",
        original, size, string_section + size_field,
        width, 0, little,
        UEEC_ELF_INVALID_STRING_OFFSET
    );

    memcpy(data, original, size);
    data[size - 1] = 'X';

    table_error(
        "Malformed linked string table",
        data, size, 2,
        UEEC_ELF_INVALID_STRING_TABLE
    );

    bad_field(
        "Compressed symbol table",
        original, size, symbol_section + 8,
        width, SHF_COMPRESSED, little,
        UEEC_ELF_UNSUPPORTED_COMPRESSED_SECTION
    );

    bad_field(
        "Compressed linked string table",
        original, size, string_section + 8,
        width, SHF_COMPRESSED, little,
        UEEC_ELF_UNSUPPORTED_COMPRESSED_SECTION
    );

    bad_field(
        "Symbol table offset beyond file",
        original, size, symbol_section + off_field,
        width, size + 1, little,
        UEEC_ELF_INVALID_SECTION_PAYLOAD
    );

    table_error(
        "Truncated symbol payload",
        original, strings_offset - 1, 2,
        UEEC_ELF_INVALID_SECTION_PAYLOAD
    );

    table_error(
        "Truncated linked string table",
        original, size - 1, 2,
        UEEC_ELF_INVALID_STRING_TABLE
    );

    table_error(
        "Truncated section table",
        original, symbols_offset - 1, 2,
        UEEC_ELF_INVALID_SECTION_TABLE
    );

    table_error(
        "Truncated ELF header",
        original, header_size - 1, 2,
        UEEC_ELF_TRUNCATED
    );
}

int main(void)
{
    uint8_t data[64] = {0};

    ueec_elf_symbol_table table;
    ueec_elf_symbol symbol;
    ueec_elf_string_view view;

    report(
        "NULL symbol table input",
        ueec_elf_get_symbol_table(
            NULL, 0, 0, &table
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    report(
        "NULL symbol table output",
        ueec_elf_get_symbol_table(
            data, sizeof(data), 0, NULL
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    report(
        "NULL symbol input",
        ueec_elf_parse_symbol(
            NULL, 0, 0, 0, &symbol
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    report(
        "NULL symbol output",
        ueec_elf_parse_symbol(
            data, sizeof(data), 0, 0, NULL
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    report(
        "NULL symbol name input",
        ueec_elf_get_symbol_name(
            NULL, 0, 0, 0, &view
        ) == UEEC_ELF_INVALID_ARGUMENT
    );

    report(
        "NULL symbol name output",
        ueec_elf_get_symbol_name(
            data, sizeof(data), 0, 0, NULL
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

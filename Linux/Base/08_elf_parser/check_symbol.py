from pathlib import Path
import os
import re
import struct
import subprocess

TYPES = {
    "NOTYPE": 0,
    "OBJECT": 1,
    "FUNC": 2,
    "SECTION": 3,
    "FILE": 4,
    "COMMON": 5,
    "TLS": 6,
    "IFUNC": 10,
}

BINDINGS = {
    "LOCAL": 0,
    "GLOBAL": 1,
    "WEAK": 2,
    "UNIQUE": 10,
}

VISIBILITY = {
    "DEFAULT": 0,
    "INTERNAL": 1,
    "HIDDEN": 2,
    "PROTECTED": 3,
}

SPECIAL_INDICES = {
    "UND": 0,
    "ABS": 0xFFF1,
    "COM": 0xFFF2,
}


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def run(*args):
    env = dict(os.environ)
    env["LC_ALL"] = "C"

    return subprocess.check_output(
        args, text=True, env=env
    )


def get_string(strings, offset):
    require(
        offset < len(strings),
        "Invalid string offset"
    )

    end = strings.find(b"\x00", offset)

    require(
        end >= offset,
        "Missing string terminator"
    )

    return strings[offset:end]


def binary_reference(path):
    data = path.read_bytes()

    require(data[:4] == b"\x7fELF", "Invalid magic")
    require(data[4] in (1, 2), "Invalid class")
    require(data[5] in (1, 2), "Invalid encoding")

    elf64 = data[4] == 2
    endian = "<" if data[5] == 1 else ">"

    if elf64:
        header_format = endian + "16sHHIQQQIHHHHHH"
        section_format = endian + "IIQQQQIIQQ"
        symbol_format = endian + "IBBHQQ"
    else:
        header_format = endian + "16sHHIIIIIHHHHHH"
        section_format = endian + "IIIIIIIIII"
        symbol_format = endian + "IIIBBH"

    header = struct.unpack_from(header_format, data)

    table_offset = header[6]
    entry_size = header[11]
    count = header[12]
    name_index = header[13]

    require(
        entry_size == struct.calcsize(section_format),
        "Invalid section header size"
    )

    require(
        table_offset + count * entry_size <= len(data),
        "Invalid section table range"
    )

    require(
        0 < name_index < count,
        "Invalid section name table index"
    )

    sections = [
        struct.unpack_from(
            section_format,
            data,
            table_offset + index * entry_size
        )
        for index in range(count)
    ]

    def payload(section):
        offset = section[4]
        size = section[5]

        require(
            offset + size <= len(data),
            "Invalid payload range"
        )

        return data[offset:offset + size]

    section_strings = payload(sections[name_index])

    section_names = {
        index: get_string(section_strings, section[0])
        for index, section in enumerate(sections)
    }

    tables = {}

    for table_index, section in enumerate(sections):
        if section[1] not in (2, 11):
            continue

        size = section[5]
        link = section[6]
        info = section[7]
        entsize = section[9]

        require(
            entsize == struct.calcsize(symbol_format),
            "Invalid symbol entry size"
        )

        require(
            size > 0 and size % entsize == 0,
            "Invalid symbol table size"
        )

        require(
            0 < link < count and sections[link][1] == 3,
            "Invalid linked string table"
        )

        symbol_data = payload(section)
        strings = payload(sections[link])

        symbol_count = size // entsize

        symbols = {}

        for index in range(symbol_count):
            fields = struct.unpack_from(
                symbol_format,
                symbol_data,
                index * entsize
            )

            if elf64:
                name, st_info, other, shndx, value, length = fields
            else:
                name, value, length, st_info, other, shndx = fields

            symbols[index] = {
                "Name offset": name,
                "Name": get_string(strings, name),
                "Value": value,
                "Size": length,
                "Info": st_info,
                "Other": other,
                "Bind": st_info >> 4,
                "Type": st_info & 15,
                "Visibility": other & 3,
                "Section index": shndx,
            }

        tables[table_index] = {
            "String table index": link,
            "Entry count": symbol_count,
            "Entry size": entsize,
            "First nonlocal": info,
            "symbols": symbols,
        }

    return section_names, tables


def decode_name(value):
    require(
        len(value) >= 2
        and value[0] == '"'
        and value[-1] == '"',
        "Invalid quoted symbol name"
    )

    return re.sub(
        rb"\\x([0-9A-F]{2})",
        lambda match: bytes([int(match.group(1), 16)]),
        value[1:-1].encode("ascii")
    )


def parser_reference(path):
    output = run("./elf_symbol_info", str(path))

    require(
        "Symbol table decoding: PASS" in output,
        "UEEC symbol parser failed"
    )

    tables = {}

    current_table = None
    current_symbol = None

    table_fields = {
        "String table index",
        "Entry count",
        "Entry size",
        "First nonlocal",
    }

    symbol_fields = {
        "Name offset",
        "Name",
        "Value",
        "Size",
        "Info",
        "Other",
        "Bind",
        "Type",
        "Visibility",
        "Section index",
    }

    for line in output.splitlines():
        match = re.fullmatch(
            r"Symbol table \[(\d+)\]", line
        )

        if match:
            current_table = int(match.group(1))
            current_symbol = None

            require(
                current_table not in tables,
                "Duplicate symbol table"
            )

            tables[current_table] = {"symbols": {}}
            continue

        match = re.fullmatch(
            r"Symbol \[(\d+)\]", line
        )

        if match:
            require(
                current_table is not None,
                "Missing symbol table"
            )

            current_symbol = int(match.group(1))

            symbols = tables[current_table]["symbols"]

            require(
                current_symbol not in symbols,
                "Duplicate symbol"
            )

            symbols[current_symbol] = {}
            continue

        if not line.startswith("  "):
            continue

        key, separator, value = line.strip().partition(":")

        if not separator or current_table is None:
            continue

        value = value.strip()

        if current_symbol is None and key in table_fields:
            tables[current_table][key] = int(value, 0)

        elif current_symbol is not None and key in symbol_fields:
            symbol = tables[current_table]["symbols"][current_symbol]

            if key == "Name":
                symbol[key] = decode_name(value)
            else:
                symbol[key] = int(value, 0)

    table_count = re.search(
        r"^Symbol tables: (\d+)$",
        output,
        re.MULTILINE
    )

    symbol_count = re.search(
        r"^Total symbols: (\d+)$",
        output,
        re.MULTILINE
    )

    require(
        table_count is not None and symbol_count is not None,
        "Missing parser summary"
    )

    require(
        int(table_count.group(1)) == len(tables),
        "Incorrect table count"
    )

    require(
        int(symbol_count.group(1)) ==
        sum(len(table["symbols"]) for table in tables.values()),
        "Incorrect symbol count"
    )

    return tables


def readelf_reference(path, names, tables):
    output = run("readelf", "-sW", str(path))

    current_table = None
    seen_tables = set()
    seen_symbols = set()

    for line in output.splitlines():
        match = re.fullmatch(
            r"Symbol table '(.+)' contains "
            r"(\d+) entr(?:y|ies):",
            line
        )

        if match:
            name = match.group(1).encode("ascii")

            indices = [
                index for index in tables
                if names[index] == name
            ]

            require(
                len(indices) == 1,
                "Missing or ambiguous symbol table"
            )

            current_table = indices[0]

            require(
                current_table not in seen_tables,
                "Duplicate readelf table"
            )

            seen_tables.add(current_table)

            require(
                tables[current_table]["Entry count"]
                == int(match.group(2)),
                "readelf symbol count mismatch"
            )

            continue

        match = re.match(
            r"^\s*(\d+):\s+(.*)$", line
        )

        if not match:
            continue

        require(
            current_table is not None,
            "Unexpected readelf symbol"
        )

        index = int(match.group(1))

        tokens = match.group(2).split(maxsplit=6)

        require(
            len(tokens) in (6, 7),
            "Unexpected readelf symbol format"
        )

        value, size, symbol_type, binding, visibility, ndx = \
            tokens[:6]

        display_name = (
            tokens[6].encode("ascii")
            if len(tokens) == 7 else b""
        )

        reference_index = (
            SPECIAL_INDICES[ndx]
            if ndx in SPECIAL_INDICES
            else int(ndx)
        )

        symbol = tables[current_table]["symbols"][index]

        expected = {
            "Value": int(value, 16),
            "Size": int(size, 0),
            "Type": TYPES[symbol_type],
            "Bind": BINDINGS[binding],
            "Visibility": VISIBILITY[visibility],
            "Section index": reference_index,
        }

        for key, expected_value in expected.items():
            require(
                symbol[key] == expected_value,
                f"Symbol {index}: {key} mismatch"
            )

        accepted_names = {symbol["Name"]}

        # GNU readelf may display the section name
        # for an unnamed STT_SECTION symbol.

        if symbol["Type"] == 3 and not symbol["Name"]:
            if reference_index in names:
                accepted_names.add(names[reference_index])

        require(
            display_name in accepted_names,
            f"Symbol {index}: name mismatch"
        )

        key = (current_table, index)

        require(
            key not in seen_symbols,
            "Duplicate readelf symbol"
        )

        seen_symbols.add(key)

    expected_symbols = {
        (table_index, symbol_index)
        for table_index, table in tables.items()
        for symbol_index in table["symbols"]
    }

    require(
        seen_tables == set(tables),
        "readelf table coverage mismatch"
    )

    require(
        seen_symbols == expected_symbols,
        "readelf symbol coverage mismatch"
    )


groups = [
    (
        [Path("../03_bss/bss.o")],
        1
    ),
    (
        [
            Path("../04_functions/functions.o"),
            Path("../04_functions/functions.sections.o")
        ],
        2
    ),
    (
        sorted(Path("../05_relocations").glob("*.elf")),
        8
    ),
    (
        [
            Path("../06_multiple_objects/main.o"),
            Path("../06_multiple_objects/add.o"),
            Path("../06_multiple_objects/multiply.o"),
            Path("../06_multiple_objects/modules.reference.elf")
        ],
        4
    ),
    (
        sorted(Path("../07_multi_architecture").glob("*.o")),
        38
    )
]

files = []

for group, expected_count in groups:
    require(
        len(group) == expected_count,
        "Unexpected artifact count"
    )

    files.extend(group)

passed = 0
failed = 0
total_tables = 0
total_symbols = 0

for path in files:
    try:
        names, expected = binary_reference(path)
        actual = parser_reference(path)

        require(
            actual == expected,
            "Binary symbol comparison failed"
        )

        readelf_reference(path, names, actual)

        count = sum(
            len(table["symbols"])
            for table in actual.values()
        )

        passed += 1
        total_tables += len(actual)
        total_symbols += count

        print(
            f"{path.name}: PASS "
            f"({len(actual)} tables, {count} symbols)"
        )

    except Exception as error:
        failed += 1
        print(f"{path.name}: FAIL ({error})")

print()
print(f"Files passed:      {passed}")
print(f"Files failed:      {failed}")
print(f"Total files:       {passed + failed}")
print(f"Tables checked:    {total_tables}")
print(f"Symbols checked:   {total_symbols}")
print(f"Symbol fields:     {total_symbols * 10}")

ok = failed == 0 and passed == 53

print()
print("Symbol comparison:", "PASS" if ok else "FAIL")

raise SystemExit(0 if ok else 1)

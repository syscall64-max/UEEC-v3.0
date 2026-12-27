from pathlib import Path
import os
import re
import struct
import subprocess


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
    require(offset < len(strings), "Invalid string offset")

    end = strings.find(b"\x00", offset)

    require(end >= offset, "Missing string terminator")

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
        "Invalid section entry size"
    )

    require(
        table_offset + count * entry_size <= len(data),
        "Invalid section table range"
    )

    require(
        0 < name_index < count,
        "Invalid section name index"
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
            "Invalid section payload"
        )

        return data[offset:offset + size]

    names_data = payload(sections[name_index])

    names = {
        index: get_string(names_data, section[0])
        for index, section in enumerate(sections)
    }

    def symbol_reference(table_index, symbol_index):
        require(
            table_index < count,
            "Invalid linked symbol table index"
        )

        table = sections[table_index]

        require(
            table[1] in (2, 11),
            "Invalid linked symbol table type"
        )

        entry = table[9]

        require(
            entry == struct.calcsize(symbol_format),
            "Invalid symbol entry size"
        )

        require(
            symbol_index < table[5] // entry,
            "Invalid relocation symbol index"
        )

        symbol_data = payload(table)

        fields = struct.unpack_from(
            symbol_format,
            symbol_data,
            symbol_index * entry
        )

        if elf64:
            name, info, other, shndx, value, size = fields
        else:
            name, value, size, info, other, shndx = fields

        string_index = table[6]

        require(
            string_index < count,
            "Invalid linked string table index"
        )

        strings = payload(sections[string_index])

        return {
            "name": get_string(strings, name),
            "value": value,
            "type": info & 15,
            "section": shndx,
        }

    tables = {}
    references = {}

    for index, section in enumerate(sections):
        if section[1] not in (4, 9):
            continue

        rela = section[1] == 4

        if elf64:
            record_format = endian + ("QQq" if rela else "QQ")
            shift = 32
            mask = 0xFFFFFFFF
        else:
            record_format = endian + ("IIi" if rela else "II")
            shift = 8
            mask = 0xFF

        entsize = struct.calcsize(record_format)

        require(
            section[9] == entsize,
            "Invalid relocation entry size"
        )

        require(
            section[5] % entsize == 0,
            "Invalid relocation entry count"
        )

        records_data = payload(section)
        record_count = len(records_data) // entsize

        records = {}

        for n in range(record_count):
            fields = struct.unpack_from(
                record_format,
                records_data,
                n * entsize
            )

            offset = fields[0]
            info = fields[1]

            symbol_index = info >> shift
            relocation_type = info & mask

            symbol = symbol_reference(
                section[6], symbol_index
            )

            references[(index, n)] = symbol

            records[n] = {
                "Offset": offset,
                "Info": info,
                "Symbol index": symbol_index,
                "Type": relocation_type,
                "Symbol name": symbol["name"],
                "Addend": fields[2] if rela else "IMPLICIT",
            }

        tables[index] = {
            "Format": "RELA" if rela else "REL",
            "Symbol table index": section[6],
            "Target section index": section[7],
            "Entry count": record_count,
            "Entry size": entsize,
            "records": records,
        }

    return names, tables, references


def decode_name(value):
    require(
        value.startswith('"') and value.endswith('"'),
        "Invalid quoted symbol name"
    )

    return re.sub(
        rb"\\x([0-9A-F]{2})",
        lambda match: bytes([int(match.group(1), 16)]),
        value[1:-1].encode("ascii")
    )


def parser_reference(path):
    output = run("./elf_relocation_info", str(path))

    require(
        "Relocation table decoding: PASS" in output,
        "UEEC relocation parser failed"
    )

    tables = {}
    current_table = None
    current_record = None

    table_fields = {
        "Format",
        "Symbol table index",
        "Target section index",
        "Entry count",
        "Entry size",
    }

    record_fields = {
        "Offset",
        "Info",
        "Symbol index",
        "Type",
        "Symbol name",
        "Addend",
    }

    for line in output.splitlines():
        match = re.fullmatch(
            r"Relocation table \[(\d+)\]", line
        )

        if match:
            current_table = int(match.group(1))
            current_record = None

            require(
                current_table not in tables,
                "Duplicate relocation table"
            )

            tables[current_table] = {"records": {}}
            continue

        match = re.fullmatch(
            r"Relocation \[(\d+)\]", line
        )

        if match:
            require(
                current_table is not None,
                "Missing relocation table"
            )

            current_record = int(match.group(1))

            records = tables[current_table]["records"]

            require(
                current_record not in records,
                "Duplicate relocation record"
            )

            records[current_record] = {}
            continue

        if current_table is None or not line.startswith("  "):
            continue

        key, separator, value = line.strip().partition(":")

        if not separator:
            continue

        value = value.strip()

        if current_record is None and key in table_fields:
            tables[current_table][key] = (
                value if key == "Format" else int(value, 0)
            )

        elif current_record is not None and key in record_fields:
            record = tables[current_table]["records"][current_record]

            if key == "Symbol name":
                record[key] = decode_name(value)

            elif key == "Addend" and value == "IMPLICIT":
                record[key] = value

            else:
                record[key] = int(value, 0)

    table_count = re.search(
        r"^Relocation tables: (\d+)$",
        output,
        re.MULTILINE
    )

    record_count = re.search(
        r"^Total relocations: (\d+)$",
        output,
        re.MULTILINE
    )

    require(
        table_count is not None and record_count is not None,
        "Missing parser summary"
    )

    require(
        int(table_count.group(1)) == len(tables),
        "Table count mismatch"
    )

    require(
        int(record_count.group(1)) ==
        sum(len(table["records"]) for table in tables.values()),
        "Record count mismatch"
    )

    return tables


def readelf_reference(path, names, tables, references):
    output = run("readelf", "-rW", str(path))

    current_table = None
    position = 0

    seen_tables = set()
    seen_records = set()

    for line in output.splitlines():
        match = re.fullmatch(
            r"Relocation section '(.+)' at offset "
            r"0x[0-9a-fA-F]+ contains "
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
                "Missing or ambiguous relocation section"
            )

            current_table = indices[0]
            position = 0

            require(
                current_table not in seen_tables,
                "Duplicate readelf relocation table"
            )

            seen_tables.add(current_table)

            require(
                tables[current_table]["Entry count"]
                == int(match.group(2)),
                "readelf relocation count mismatch"
            )

            continue

        match = re.fullmatch(
            r"\s*([0-9a-fA-F]+)\s+"
            r"([0-9a-fA-F]+)\s+"
            r"(\S+)(?:\s+(.*))?",
            line
        )

        if not match or current_table is None:
            continue

        table = tables[current_table]

        require(
            position in table["records"],
            "Unexpected readelf relocation"
        )

        record = table["records"][position]

        require(
            record["Offset"] == int(match.group(1), 16),
            "readelf relocation offset mismatch"
        )

        require(
            record["Info"] == int(match.group(2), 16),
            "readelf r_info mismatch"
        )

        symbol = references[(current_table, position)]

        tail = (match.group(4) or "").strip()

        if record["Symbol index"] != 0:
            value_match = re.fullmatch(
                r"([0-9a-fA-F]+)(?:\s+(.*))?",
                tail
            )

            require(
                value_match is not None,
                "Missing readelf symbol value"
            )

            require(
                int(value_match.group(1), 16) == symbol["value"],
                "readelf symbol value mismatch"
            )

            tail = (value_match.group(2) or "").strip()

        if table["Format"] == "RELA":
            addend_match = re.search(
                r"(?:^|\s)([+-])\s*([0-9a-fA-F]+)$",
                tail
            )

            if addend_match:
                addend = int(addend_match.group(2), 16)

                if addend_match.group(1) == "-":
                    addend = -addend

                tail = tail[:addend_match.start()].strip()

            else:
                require(
                    record["Symbol index"] == 0
                    and re.fullmatch(
                        r"[0-9a-fA-F]+", tail
                    ) is not None,
                    "Missing readelf explicit addend"
                )

                addend = int(tail, 16)
                tail = ""

            require(
                record["Addend"] == addend,
                "readelf addend mismatch"
            )

        accepted_names = {record["Symbol name"]}

        if symbol["type"] == 3 and not symbol["name"]:
            if symbol["section"] in names:
                accepted_names.add(names[symbol["section"]])

        require(
            tail.encode("ascii") in accepted_names,
            "readelf relocation symbol name mismatch"
        )

        seen_records.add((current_table, position))

        position += 1

    expected_records = {
        (index, n)
        for index, table in tables.items()
        for n in table["records"]
    }

    expected_tables = {
        index for index, table in tables.items()
        if table["Entry count"] != 0
    }

    require(
        expected_tables <= seen_tables <= set(tables),
        "readelf relocation table coverage mismatch"
    )

    require(
        seen_records == expected_records,
        "readelf relocation record coverage mismatch"
    )


groups = [
    (sorted(Path("../01_write").glob("*.o")), 2),
    (sorted(Path("../02_data").glob("*.o")), 2),
    (sorted(Path("../03_bss").glob("*.o")), 2),
    (sorted(Path("../04_functions").glob("*.o")), 2),
    (sorted(Path("../05_relocations").glob("*.elf")), 8),
    (
        [
            Path("../06_multiple_objects/main.o"),
            Path("../06_multiple_objects/add.o"),
            Path("../06_multiple_objects/multiply.o"),
            Path("../06_multiple_objects/modules.reference.elf")
        ],
        4
    ),
    (sorted(Path("../07_multi_architecture").glob("*.o")), 38)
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
total_records = 0
rel_records = 0
rela_records = 0
no_relocations = 0

for path in files:
    try:
        names, expected, references = binary_reference(path)
        actual = parser_reference(path)

        require(
            actual == expected,
            "Binary relocation comparison failed"
        )

        readelf_reference(
            path, names, actual, references
        )

        count = sum(
            len(table["records"])
            for table in actual.values()
        )

        if count == 0:
            no_relocations += 1

        for table in actual.values():
            if table["Format"] == "REL":
                rel_records += len(table["records"])
            else:
                rela_records += len(table["records"])

        passed += 1
        total_tables += len(actual)
        total_records += count

        print(
            f"{path.name}: PASS "
            f"({len(actual)} tables, {count} relocations)"
        )

    except Exception as error:
        failed += 1
        print(f"{path.name}: FAIL ({error})")

print()
print(f"Files passed:         {passed}")
print(f"Files failed:         {failed}")
print(f"Total files:          {passed + failed}")
print(f"Relocation tables:    {total_tables}")
print(f"Relocations checked:  {total_records}")
print(f"REL records:          {rel_records}")
print(f"RELA records:         {rela_records}")
print(f"No relocation files:  {no_relocations}")

ok = failed == 0 and passed == 58

print()
print("Relocation comparison:", "PASS" if ok else "FAIL")

raise SystemExit(0 if ok else 1)

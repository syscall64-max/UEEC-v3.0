from pathlib import Path
import os
import re
import struct
import subprocess

FIELDS = (
    "Name offset",
    "Type",
    "Flags",
    "Address",
    "Offset",
    "Size",
    "Link",
    "Info",
    "Alignment",
    "Entry size",
)

TABLE_FIELDS = (
    "Section count",
    "Section table offset",
    "Section entry size",
    "Section name index",
)

SECTION_TYPES = {
    "NULL": 0,
    "PROGBITS": 1,
    "SYMTAB": 2,
    "STRTAB": 3,
    "RELA": 4,
    "HASH": 5,
    "DYNAMIC": 6,
    "NOTE": 7,
    "NOBITS": 8,
    "REL": 9,
    "SHLIB": 10,
    "DYNSYM": 11,
    "INIT_ARRAY": 14,
    "FINI_ARRAY": 15,
    "PREINIT_ARRAY": 16,
    "GROUP": 17,
    "SYMTAB_SHNDX": 18,
    "GNU_ATTRIBUTES": 0x6FFFFFF5,
    "GNU_HASH": 0x6FFFFFF6,
    "ARM_EXIDX": 0x70000001,
    "ARM_ATTRIBUTES": 0x70000003,
    "RISCV_ATTRIBUTES": 0x70000003,
    "X86_64_UNWIND": 0x70000001,
}

SECTION_FLAGS = {
    "W": 0x1,
    "A": 0x2,
    "X": 0x4,
    "M": 0x10,
    "S": 0x20,
    "I": 0x40,
    "L": 0x80,
    "O": 0x100,
    "G": 0x200,
    "T": 0x400,
    "C": 0x800,
    "R": 0x200000,
    "E": 0x800000,
}


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def run(*args):
    env = dict(os.environ)
    env["LC_ALL"] = "C"

    return subprocess.check_output(
        args,
        text=True,
        env=env
    )


def binary_reference(path):
    data = path.read_bytes()

    require(
        data[:4] == b"\x7fELF",
        "Invalid ELF magic"
    )

    elf_class = data[4]
    encoding = data[5]

    require(elf_class in (1, 2), "Invalid class")
    require(encoding in (1, 2), "Invalid encoding")

    endian = "<" if encoding == 1 else ">"

    if elf_class == 2:
        header_format = endian + "16sHHIQQQIHHHHHH"
        section_format = endian + "IIQQQQIIQQ"
    else:
        header_format = endian + "16sHHIIIIIHHHHHH"
        section_format = endian + "IIIIIIIIII"

    header = struct.unpack_from(header_format, data)

    offset = header[6]
    entry_size = header[11]
    count = header[12]
    name_index = header[13]

    require(
        entry_size == struct.calcsize(section_format),
        "Unexpected section entry size"
    )

    require(
        offset + count * entry_size <= len(data),
        "Section table exceeds file"
    )

    table = {
        "Section count": count,
        "Section table offset": offset,
        "Section entry size": entry_size,
        "Section name index": name_index,
    }

    sections = {}

    for index in range(count):
        values = struct.unpack_from(
            section_format,
            data,
            offset + index * entry_size
        )

        sections[index] = dict(zip(FIELDS, values))

    return table, sections


def parser_output(path):
    output = run("./elf_section_info", str(path))

    require(
        "Section table decoding: PASS" in output,
        "Parser reported failure"
    )

    table = {}
    sections = {}
    current = None

    for line in output.splitlines():
        match = re.fullmatch(
            r"Section \[(\d+)\]", line
        )

        if match:
            current = int(match.group(1))

            require(
                current not in sections,
                "Duplicate section index"
            )

            sections[current] = {}
            continue

        match = re.fullmatch(
            r"([^:]+):\s+(.+)", line
        )

        if not match:
            continue

        key = match.group(1).strip()
        value = match.group(2)

        if key in TABLE_FIELDS and current is None:
            table[key] = int(value, 0)

        elif current is not None and key in FIELDS:
            sections[current][key] = int(value, 0)

    return table, sections


def readelf_reference(path, table, sections):
    output = run("readelf", "-SW", str(path))

    match = re.search(
        r"There are (\d+) section headers, "
        r"starting at offset (0x[0-9a-fA-F]+)",
        output
    )

    require(match is not None, "Missing readelf summary")

    require(
        int(match.group(1)) == table["Section count"],
        "readelf section count mismatch"
    )

    require(
        int(match.group(2), 16)
        == table["Section table offset"],
        "readelf section table offset mismatch"
    )

    seen = set()

    for line in output.splitlines():
        match = re.match(
            r"^\s*\[\s*(\d+)\]\s+(.*)$",
            line
        )

        if not match:
            continue

        index = int(match.group(1))
        tokens = match.group(2).split()

        require(index in sections, "Unexpected index")
        require(index not in seen, "Duplicate index")

        seen.add(index)

        if index != 0:
            tokens = tokens[1:]

        type_name = tokens[0]

        require(
            type_name in SECTION_TYPES,
            f"Unrecognized readelf type: {type_name}"
        )

        flags_text = "".join(tokens[5:-3])
        flags = 0

        for flag in flags_text:
            require(
                flag in SECTION_FLAGS,
                f"Unrecognized readelf flag: {flag}"
            )

            flags |= SECTION_FLAGS[flag]

        expected = {
            "Type": SECTION_TYPES[type_name],
            "Address": int(tokens[1], 16),
            "Offset": int(tokens[2], 16),
            "Size": int(tokens[3], 16),
            "Entry size": int(tokens[4], 16),
            "Flags": flags,
            "Link": int(tokens[-3]),
            "Info": int(tokens[-2]),
            "Alignment": int(tokens[-1]),
        }

        for field, value in expected.items():
            require(
                sections[index][field] == value,
                f"Section {index}: {field} mismatch"
            )

    require(
        seen == set(sections),
        "readelf section index mismatch"
    )


groups = [
    (
        sorted(Path("../07_multi_architecture").glob("*.o")),
        38
    ),
    (
        sorted(Path("../05_relocations").glob("*.elf")),
        8
    ),
    (
        [Path("../06_multiple_objects/modules.reference.elf")],
        1
    ),
    (
        [Path("../03_bss/bss.o")],
        1
    ),
]

files = []

for group, expected_count in groups:
    require(
        len(group) == expected_count,
        "Unexpected input artifact count"
    )

    files.extend(group)

passed = 0
failed = 0
total_sections = 0

for path in files:
    try:
        reference_table, reference_sections = \
            binary_reference(path)

        actual_table, actual_sections = \
            parser_output(path)

        require(
            actual_table == reference_table,
            "Section table metadata mismatch"
        )

        require(
            actual_sections == reference_sections,
            "Section metadata mismatch"
        )

        readelf_reference(
            path,
            actual_table,
            actual_sections
        )

        count = len(actual_sections)
        total_sections += count
        passed += 1

        print(f"{path.name}: PASS ({count} sections)")

    except Exception as error:
        failed += 1
        print(f"{path.name}: FAIL ({error})")

print()
print(f"Files passed:     {passed}")
print(f"Files failed:     {failed}")
print(f"Total files:      {passed + failed}")
print(f"Sections checked: {total_sections}")
print(f"Section fields:   {total_sections * len(FIELDS)}")

raise SystemExit(1 if failed else 0)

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
        args,
        text=True,
        env=env
    )


def binary_reference(path):
    data = path.read_bytes()

    require(data[:4] == b"\x7fELF", "Invalid magic")
    require(data[4] in (1, 2), "Invalid ELF class")
    require(data[5] in (1, 2), "Invalid encoding")

    endian = "<" if data[5] == 1 else ">"

    if data[4] == 2:
        header_format = endian + "16sHHIQQQIHHHHHH"
        section_format = endian + "IIQQQQIIQQ"
    else:
        header_format = endian + "16sHHIIIIIHHHHHH"
        section_format = endian + "IIIIIIIIII"

    header = struct.unpack_from(header_format, data)

    section_offset = header[6]
    entry_size = header[11]
    count = header[12]
    name_index = header[13]

    require(
        entry_size == struct.calcsize(section_format),
        "Invalid section entry size"
    )

    require(
        section_offset + count * entry_size <= len(data),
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
            section_offset + index * entry_size
        )
        for index in range(count)
    ]

    name_section = sections[name_index]

    require(
        name_section[1] == 3,
        "Name section is not SHT_STRTAB"
    )

    offset = name_section[4]
    size = name_section[5]

    require(
        offset + size <= len(data),
        "Invalid string table range"
    )

    strings = data[offset:offset + size]

    require(
        len(strings) > 0
        and strings[0] == 0
        and strings[-1] == 0,
        "Invalid string table terminators"
    )

    names = {}

    for index, section in enumerate(sections):
        start = section[0]

        require(
            start < len(strings),
            f"Invalid sh_name: {index}"
        )

        end = strings.find(b"\x00", start)

        require(
            end >= start,
            f"Unterminated section name: {index}"
        )

        names[index] = strings[start:end]

    return count, name_index, names


def decode_cli_string(value):
    require(
        re.fullmatch(
            r'(?:[\x20-\x21\x23-\x5B\x5D-\x7E]'
            r'|\\x[0-9A-F]{2})*',
            value
        ) is not None,
        "Invalid CLI string encoding"
    )

    return re.sub(
        rb"\\x([0-9A-F]{2})",
        lambda match: bytes([int(match.group(1), 16)]),
        value.encode("ascii")
    )


def parser_reference(path):
    output = run("./elf_string_info", str(path))

    require(
        "Section name decoding: PASS" in output,
        "UEEC parser failed"
    )

    count_match = re.search(
        r"^Section count: (\d+)$",
        output,
        re.MULTILINE
    )

    index_match = re.search(
        r"^Section name table: (\d+)$",
        output,
        re.MULTILINE
    )

    require(
        count_match is not None
        and index_match is not None,
        "Missing parser metadata"
    )

    names = {}

    pattern = (
        r'^Section \[(\d+)\]: "(.*)" '
        r'\(length: (\d+)\)$'
    )

    for line in output.splitlines():
        match = re.fullmatch(pattern, line)

        if not match:
            continue

        index = int(match.group(1))
        name = decode_cli_string(match.group(2))
        length = int(match.group(3))

        require(
            index not in names,
            f"Duplicate section index: {index}"
        )

        require(
            len(name) == length,
            f"Incorrect string length: {index}"
        )

        names[index] = name

    return (
        int(count_match.group(1)),
        int(index_match.group(1)),
        names
    )


def readelf_reference(path):
    output = run("readelf", "-SW", str(path))

    names = {}

    for line in output.splitlines():
        match = re.match(
            r"^\s*\[\s*(\d+)\]\s+(.*)$",
            line
        )

        if not match:
            continue

        index = int(match.group(1))
        tokens = match.group(2).split()

        require(
            index not in names,
            f"Duplicate readelf index: {index}"
        )

        if index == 0:
            names[index] = b""
        else:
            names[index] = tokens[0].encode("ascii")

    return names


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
total_names = 0
total_bytes = 0

for path in files:
    try:
        count, name_index, expected = binary_reference(path)

        actual_count, actual_index, actual = \
            parser_reference(path)

        reference = readelf_reference(path)

        require(
            actual_count == count,
            "Section count mismatch"
        )

        require(
            actual_index == name_index,
            "Section name table index mismatch"
        )

        require(
            actual == expected,
            "Binary section name comparison failed"
        )

        require(
            actual == reference,
            "GNU readelf name comparison failed"
        )

        require(
            len(actual) == count,
            "Section name count mismatch"
        )

        passed += 1
        total_names += count
        total_bytes += sum(len(name) for name in actual.values())

        print(f"{path.name}: PASS ({count} names)")

    except Exception as error:
        failed += 1
        print(f"{path.name}: FAIL ({error})")

print()
print(f"Files passed:  {passed}")
print(f"Files failed:  {failed}")
print(f"Total files:   {passed + failed}")
print(f"Names checked: {total_names}")
print(f"Name bytes:    {total_bytes}")

raise SystemExit(1 if failed else 0)

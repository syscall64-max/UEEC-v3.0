from collections import Counter
from pathlib import Path
import os
import struct
import subprocess


PROFILES = {
    "x86_64":     (2, 1, 62),
    "i386":       (1, 1, 3),
    "x32":        (1, 1, 62),
    "aarch64":    (2, 1, 183),
    "aarch64_be": (2, 2, 183),
    "armv7":      (1, 1, 40),
    "rv64":       (2, 1, 243),
    "rv32":       (1, 1, 243),
}

STAT_FIELDS = (
    "Section count",
    "Section names",
    "Section name bytes",
    "Inactive sections",
    "File sections",
    "Zero-fill sections",
    "File bytes",
    "Zero-fill bytes",
    "Symbol tables",
    "Symbols",
    "Symbol name bytes",
    "REL tables",
    "RELA tables",
    "REL records",
    "RELA records",
)

HEADER_FIELDS = (
    "Class",
    "Encoding",
    "Machine",
    "ELF type",
    "Flags",
    "Entry",
)


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def get_profile(path):
    if path.parent.name == "07_multi_architecture":
        return path.stem.split(".", 1)[1]

    return "x86_64"


def get_string(strings, offset):
    require(
        offset < len(strings),
        "Invalid string offset"
    )

    end = strings.find(b"\x00", offset)

    require(
        end >= offset,
        "Unterminated string"
    )

    return strings[offset:end]


def binary_reference(path):
    data = path.read_bytes()

    require(data[:4] == b"\x7fELF", "Invalid ELF magic")
    require(data[4] in (1, 2), "Invalid ELF class")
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

    result = {
        "Class": data[4],
        "Encoding": data[5],
        "Machine": header[2],
        "ELF type": header[1],
        "Flags": header[7],
        "Entry": header[4],
    }

    result.update({
        field: 0 for field in STAT_FIELDS
    })

    shoff = header[6]
    shentsize = header[11]
    shnum = header[12]
    shstrndx = header[13]

    require(
        shentsize == struct.calcsize(section_format),
        "Incorrect section entry size"
    )

    require(
        shoff + shnum * shentsize <= len(data),
        "Section table exceeds file"
    )

    sections = [
        struct.unpack_from(
            section_format,
            data,
            shoff + index * shentsize
        )
        for index in range(shnum)
    ]

    result["Section count"] = len(sections)

    def payload(section):
        offset = section[4]
        size = section[5]

        require(
            offset + size <= len(data),
            "Invalid file payload range"
        )

        return data[offset:offset + size]

    if shstrndx:
        require(
            shstrndx < shnum,
            "Invalid section name table index"
        )

        require(
            sections[shstrndx][1] == 3,
            "Invalid section name table type"
        )

        strings = payload(sections[shstrndx])

        for section in sections:
            name = get_string(strings, section[0])

            result["Section names"] += 1
            result["Section name bytes"] += len(name)

    for section in sections:
        section_type = section[1]
        flags = section[2]
        size = section[5]
        link = section[6]
        entsize = section[9]

        # Section payload statistics.

        if section_type == 0:
            result["Inactive sections"] += 1

        elif section_type == 8:
            result["Zero-fill sections"] += 1
            result["Zero-fill bytes"] += size

        else:
            require(
                not flags & 0x800,
                "Compressed section unsupported"
            )

            raw = payload(section)

            result["File sections"] += 1
            result["File bytes"] += len(raw)

        # Symbol tables.

        if section_type in (2, 11):
            require(
                entsize == struct.calcsize(symbol_format),
                "Incorrect symbol entry size"
            )

            require(
                size > 0 and size % entsize == 0,
                "Incorrect symbol table size"
            )

            require(
                0 < link < shnum
                and sections[link][1] == 3,
                "Invalid symbol string table"
            )

            symbol_data = payload(section)
            strings = payload(sections[link])

            count = size // entsize

            result["Symbol tables"] += 1
            result["Symbols"] += count

            for index in range(count):
                fields = struct.unpack_from(
                    symbol_format,
                    symbol_data,
                    index * entsize
                )

                name = get_string(strings, fields[0])

                result["Symbol name bytes"] += len(name)

        # REL and RELA tables.

        if section_type in (4, 9):
            rela = section_type == 4

            width = 8 if elf64 else 4

            expected_size = width * (3 if rela else 2)

            require(
                entsize == expected_size,
                "Incorrect relocation entry size"
            )

            require(
                size % entsize == 0,
                "Incorrect relocation table size"
            )

            count = size // entsize

            if rela:
                result["RELA tables"] += 1
                result["RELA records"] += count
            else:
                result["REL tables"] += 1
                result["REL records"] += count

    return result


def parser_reference(path):
    env = dict(os.environ)
    env["LC_ALL"] = "C"

    output = subprocess.check_output(
        ["./elf_inspect", str(path)],
        text=True,
        env=env,
        timeout=15
    )

    require(
        "Integrated ELF inspection: PASS" in output.splitlines(),
        "Integrated inspection failed"
    )

    result = {}

    expected_fields = set(HEADER_FIELDS + STAT_FIELDS)

    for line in output.splitlines():
        key, separator, value = line.partition(":")

        if separator and key in expected_fields:
            require(
                key not in result,
                f"Duplicate output field: {key}"
            )

            result[key] = int(value.strip(), 0)

    require(
        set(result) == expected_fields,
        "Missing integrated output fields"
    )

    return result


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
            Path("../06_multiple_objects/modules.reference.elf"),
        ],
        4
    ),
    (sorted(Path("../07_multi_architecture").glob("*.o")), 38)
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

profiles = Counter()
elf_types = Counter()

totals = {
    field: 0 for field in STAT_FIELDS
}

for path in files:
    try:
        profile = get_profile(path)

        require(
            profile in PROFILES,
            f"Unknown target profile: {profile}"
        )

        expected = binary_reference(path)
        actual = parser_reference(path)

        for field in HEADER_FIELDS + STAT_FIELDS:
            require(
                actual[field] == expected[field],
                f"{field}: expected {expected[field]}, "
                f"received {actual[field]}"
            )

        observed_profile = (
            actual["Class"],
            actual["Encoding"],
            actual["Machine"]
        )

        require(
            observed_profile == PROFILES[profile],
            "Architecture profile mismatch"
        )

        expected_type = 1 if path.suffix == ".o" else 2

        require(
            actual["ELF type"] == expected_type,
            "Unexpected ELF object type"
        )

        require(
            actual["Section count"] ==
            actual["Inactive sections"] +
            actual["File sections"] +
            actual["Zero-fill sections"],
            "Section accounting mismatch"
        )

        profiles[profile] += 1
        elf_types[actual["ELF type"]] += 1

        for field in STAT_FIELDS:
            totals[field] += actual[field]

        passed += 1

        print(
            f"{path.name}: PASS "
            f"[{profile}, "
            f"{actual['Section count']} sections, "
            f"{actual['Symbols']} symbols, "
            f"{actual['REL records'] + actual['RELA records']} relocations]"
        )

    except Exception as error:
        failed += 1
        print(f"{path.name}: FAIL ({error})")

print()
print("Architecture profiles:")

for profile in PROFILES:
    print(f"  {profile:<16} {profiles[profile]}")

print()
print(f"ET_REL files:  {elf_types[1]}")
print(f"ET_EXEC files: {elf_types[2]}")

print()
print("Integrated statistics:")

for field in STAT_FIELDS:
    print(f"  {field:<24} {totals[field]}")

expected_profiles = {
    "x86_64": 25,
    "i386": 5,
    "x32": 5,
    "aarch64": 5,
    "aarch64_be": 3,
    "armv7": 5,
    "rv64": 5,
    "rv32": 5,
}

ok = (
    failed == 0
    and passed == 58
    and dict(profiles) == expected_profiles
    and elf_types[1] == 49
    and elf_types[2] == 9
    and totals["REL records"] == 7
    and totals["RELA records"] == 43
    and totals["REL tables"] + totals["RELA tables"] == 25
)

print()
print(f"Files passed: {passed}")
print(f"Files failed: {failed}")
print(f"Total files:  {passed + failed}")

print()
print(
    "Integrated multi-architecture validation:",
    "PASS" if ok else "FAIL"
)

raise SystemExit(0 if ok else 1)

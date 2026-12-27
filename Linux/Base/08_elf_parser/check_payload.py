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


def binary_reference(path):
    data = path.read_bytes()

    require(data[:4] == b"\x7fELF", "Invalid ELF magic")
    require(data[4] in (1, 2), "Invalid class")
    require(data[5] in (1, 2), "Invalid encoding")

    endian = "<" if data[5] == 1 else ">"

    if data[4] == 2:
        header_format = endian + "16sHHIQQQIHHHHHH"
        section_format = endian + "IIQQQQIIQQ"
    else:
        header_format = endian + "16sHHIIIIIHHHHHH"
        section_format = endian + "IIIIIIIIII"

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
        table_offset + entry_size * count <= len(data),
        "Section table exceeds file"
    )

    require(
        0 < name_index < count,
        "Invalid name table index"
    )

    sections = [
        struct.unpack_from(
            section_format,
            data,
            table_offset + index * entry_size
        )
        for index in range(count)
    ]

    name_section = sections[name_index]

    require(name_section[1] == 3, "Invalid name table type")

    name_offset = name_section[4]
    name_size = name_section[5]

    require(
        name_offset + name_size <= len(data),
        "Invalid name table range"
    )

    strings = data[name_offset:name_offset + name_size]

    expected = {}
    names = {}

    for index, section in enumerate(sections):
        name, kind, flags, address, offset, size, \
            link, info, alignment, entsize = section

        end = strings.find(b"\x00", name)

        require(
            name < len(strings) and end >= name,
            "Invalid section name"
        )

        names[index] = strings[name:end]

        if kind == 0:
            expected[index] = {
                "Type": kind,
                "Kind": "NONE",
                "File size": 0,
                "Logical size": 0,
                "Payload hex": b"",
            }

        elif kind == 8:
            require(
                not flags & 0x800,
                "Unsupported compressed NOBITS"
            )

            expected[index] = {
                "Type": kind,
                "Kind": "ZERO_FILL",
                "File size": 0,
                "Logical size": size,
                "Payload hex": b"",
            }

        else:
            require(
                not flags & 0x800,
                "Unsupported compressed section"
            )

            require(
                offset + size <= len(data),
                f"Section {index}: invalid payload range"
            )

            expected[index] = {
                "Type": kind,
                "Kind": "FILE",
                "File size": size,
                "Logical size": size,
                "Payload hex": data[offset:offset + size],
            }

    return count, names, expected


def parser_reference(path):
    output = run(
        "./elf_payload_info", str(path), "--hex"
    )

    require(
        "Section payload decoding: PASS" in output,
        "UEEC payload parser failed"
    )

    match = re.search(
        r"^Section count: (\d+)$",
        output,
        re.MULTILINE
    )

    require(match is not None, "Missing section count")

    count = int(match.group(1))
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

        if current is None or not line.startswith("  "):
            continue

        key, separator, value = line.strip().partition(":")

        if not separator:
            continue

        value = value.strip()

        require(
            key not in sections[current],
            "Duplicate payload field"
        )

        if key in ("Type", "File size", "Logical size"):
            sections[current][key] = int(value)

        elif key == "Kind":
            sections[current][key] = value

        elif key == "Payload hex":
            sections[current][key] = bytes.fromhex(value)

    return count, sections


def artifact_references(path):
    directory = path.parent.name
    stem = path.stem

    def item(section_name, filename):
        return (
            section_name.encode("ascii"),
            path.with_name(filename)
        )

    if directory == "07_multi_architecture":
        probe, arch = stem.split(".", 1)

        if probe in ("add", "syscall"):
            return [
                item(".text", stem + ".text.bin")
            ]

        if probe == "abi":
            return [
                item(".probe.abi", stem + ".bin")
            ]

        if probe == "reloc":
            pointer_section = (
                ".sdata" if arch in ("rv32", "rv64")
                else ".data"
            )

            return [
                item(".text", stem + ".text.bin"),
                item(
                    pointer_section,
                    stem + ".pointer.bin"
                ),
            ]

        if probe == "storage":
            rodata_section = (
                ".srodata" if arch in ("rv32", "rv64")
                else ".rodata"
            )

            return [
                item(".data", stem + ".data.bin"),
                item(".probe.layout", stem + ".layout.bin"),
                item(rodata_section, stem + ".rodata.bin"),
            ]

    if directory == "05_relocations":
        if stem == "functions.modular":
            return [
                item(
                    ".text.experiment_entry",
                    "functions.modular.entry.bin"
                )
            ]

        return [
            item(".text", stem + ".text.bin")
        ]

    if directory == "06_multiple_objects":
        return [
            item(".text.add", "add.reference.bin"),
            item(".text.main", "main.reference.bin"),
            item(".text.multiply", "multiply.reference.bin"),
        ]

    if directory == "03_bss":
        return [
            item(".text", "bss.text.bin")
        ]

    raise RuntimeError(f"Unexpected input artifact: {path}")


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
        "Unexpected input file count"
    )

    files.extend(group)

passed = 0
failed = 0

total_sections = 0
total_file_bytes = 0
total_zero_bytes = 0
total_artifacts = 0

kinds = {
    "NONE": 0,
    "FILE": 0,
    "ZERO_FILL": 0
}

for path in files:
    try:
        count, names, expected = binary_reference(path)
        actual_count, actual = parser_reference(path)

        require(
            actual_count == count,
            "Section count mismatch"
        )

        require(
            actual == expected,
            "Section payload mismatch"
        )

        refs = artifact_references(path)

        for section_name, artifact in refs:
            indices = [
                index for index, name in names.items()
                if name == section_name
            ]

            require(
                len(indices) == 1,
                f"Section missing or ambiguous: {section_name}"
            )

            section = actual[indices[0]]

            require(
                section["Kind"] == "FILE",
                f"Unexpected payload kind: {section_name}"
            )

            require(
                section["Payload hex"] == artifact.read_bytes(),
                f"Binary artifact mismatch: {artifact.name}"
            )

        for section in actual.values():
            kinds[section["Kind"]] += 1

            total_file_bytes += section["File size"]

            if section["Kind"] == "ZERO_FILL":
                total_zero_bytes += section["Logical size"]

        total_sections += count
        total_artifacts += len(refs)
        passed += 1

        print(
            f"{path.name}: PASS "
            f"({count} sections, {len(refs)} artifacts)"
        )

    except Exception as error:
        failed += 1
        print(f"{path.name}: FAIL ({error})")

print()
print(f"Files passed:         {passed}")
print(f"Files failed:         {failed}")
print(f"Total files:          {passed + failed}")
print(f"Sections checked:     {total_sections}")
print(f"Binary artifacts:     {total_artifacts}")
print(f"NONE sections:        {kinds['NONE']}")
print(f"FILE sections:        {kinds['FILE']}")
print(f"ZERO_FILL sections:   {kinds['ZERO_FILL']}")
print(f"File bytes checked:   {total_file_bytes}")
print(f"Zero-fill bytes:      {total_zero_bytes}")

ok = (
    failed == 0
    and passed == 48
    and total_sections == 470
    and total_artifacts == 74
)

print()
print("Payload comparison:", "PASS" if ok else "FAIL")

raise SystemExit(0 if ok else 1)

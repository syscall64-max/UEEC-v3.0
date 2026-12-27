from collections import Counter
from pathlib import Path
import struct
import subprocess


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def decode_elf(path):
    data = path.read_bytes()

    require(len(data) >= 16, f"{path}: truncated")
    require(data[:4] == b"\x7fELF", f"{path}: bad magic")

    elf_class = data[4]
    encoding = data[5]

    require(elf_class in (1, 2), f"{path}: bad class")
    require(encoding in (1, 2), f"{path}: bad encoding")

    endian = "<" if encoding == 1 else ">"
    elf64 = elf_class == 2

    header_format = endian + (
        "HHIQQQIHHHHHH" if elf64
        else "HHIIIIIHHHHHH"
    )

    (
        object_type,
        machine,
        version,
        entry,
        phoff,
        shoff,
        flags,
        ehsize,
        phentsize,
        phnum,
        shentsize,
        shnum,
        shstrndx
    ) = struct.unpack_from(header_format, data, 16)

    require(object_type == 1, f"{path}: not ET_REL")

    section_format = endian + (
        "IIQQQQIIQQ" if elf64
        else "IIIIIIIIII"
    )

    require(
        shentsize == struct.calcsize(section_format),
        f"{path}: bad section entry size"
    )

    require(
        shoff + shnum * shentsize <= len(data),
        f"{path}: truncated section table"
    )

    symbols = 0
    relocations = 0
    explicit_addends = 0
    implicit_addends = 0
    file_bytes = 0
    logical_bytes = 0

    for index in range(shnum):

        (
            name,
            section_type,
            section_flags,
            address,
            offset,
            size,
            link,
            info,
            alignment,
            entry_size
        ) = struct.unpack_from(
            section_format,
            data,
            shoff + index * shentsize
        )

        # SHT_NULL

        if section_type == 0:
            continue

        logical_bytes += size

        # SHT_NOBITS

        if section_type != 8:

            require(
                offset + size <= len(data),
                f"{path}: truncated section payload"
            )

            file_bytes += size

        # SHT_SYMTAB / SHT_DYNSYM

        if section_type in (2, 11):

            expected = 24 if elf64 else 16

            require(
                entry_size == expected and
                size % expected == 0,
                f"{path}: invalid symbol table"
            )

            symbols += size // expected

        # SHT_RELA

        if section_type == 4:

            expected = 24 if elf64 else 12

            require(
                entry_size == expected and
                size % expected == 0,
                f"{path}: invalid RELA table"
            )

            count = size // expected

            relocations += count
            explicit_addends += count

        # SHT_REL

        if section_type == 9:

            expected = 16 if elf64 else 8

            require(
                entry_size == expected and
                size % expected == 0,
                f"{path}: invalid REL table"
            )

            count = size // expected

            relocations += count
            implicit_addends += count

    isa = {
        3: 1,       # EM_386
        62: 2,      # EM_X86_64
        40: 3,      # EM_ARM
        183: 4      # EM_AARCH64
    }.get(machine, 0)

    if machine == 243:  # EM_RISCV
        isa = 6 if elf64 else 5

    return {
        "source_size": len(data),
        "elf_class": elf_class,
        "encoding": encoding,
        "machine": machine,
        "object_type": object_type,
        "ident_version": data[6],
        "header_version": version,
        "osabi": data[7],
        "abi_version": data[8],
        "flags": flags,
        "entry": entry,
        "section_table_offset": shoff,
        "section_entry_size": shentsize,
        "section_name_table_index": shstrndx,
        "isa": isa,
        "data_endian": encoding,
        "sections": shnum,
        "symbols": symbols,
        "relocations": relocations,
        "explicit_addends": explicit_addends,
        "implicit_addends": implicit_addends,
        "file_bytes": file_bytes,
        "logical_bytes": logical_bytes
    }


def read_ir(path):
    process = subprocess.run(
        ["./ir_info", str(path)],
        capture_output=True,
        text=True,
        check=True
    )

    result = {}

    for line in process.stdout.splitlines():

        key, separator, value = line.partition("=")

        require(
            separator == "=" and key not in result,
            f"{path}: invalid IR diagnostic output"
        )

        result[key] = int(value)

    return result


directories = (
    "01_write",
    "02_data",
    "03_bss",
    "04_functions",
    "06_multiple_objects",
    "07_multi_architecture"
)

objects = []

for directory in directories:
    objects.extend(
        sorted((Path("..") / directory).glob("*.o"))
    )

require(len(objects) == 49, "Unexpected corpus size")

totals = Counter()
profiles = Counter()
comparisons = 0

for path in objects:

    expected = decode_elf(path)
    actual = read_ir(path)

    require(
        expected.keys() == actual.keys(),
        f"{path}: metadata keys differ"
    )

    for key, expected_value in expected.items():

        actual_value = actual[key]

        require(
            actual_value == expected_value,
            f"{path}: {key}: "
            f"expected={expected_value}, "
            f"actual={actual_value}"
        )

        comparisons += 1

    profile = (
        actual["machine"],
        actual["elf_class"],
        actual["encoding"]
    )

    profiles[profile] += 1

    for key in (
        "sections",
        "symbols",
        "relocations",
        "explicit_addends",
        "implicit_addends",
        "file_bytes",
        "logical_bytes"
    ):
        totals[key] += actual[key]

    print(f"{str(path):60} PASS")

require(len(profiles) == 8, "Unexpected profile count")
require(comparisons == 49 * 23, "Unexpected comparison count")

print()
print("=== Corpus totals ===")

print(f"Objects:              {len(objects)}")
print(f"Target profiles:      {len(profiles)}")
print(f"Sections:             {totals['sections']}")
print(f"Symbols:              {totals['symbols']}")
print(f"Relocations:          {totals['relocations']}")
print(f"Explicit addends:     {totals['explicit_addends']}")
print(f"Implicit addends:     {totals['implicit_addends']}")
print(f"File payload bytes:   {totals['file_bytes']}")
print(f"Logical storage bytes:{totals['logical_bytes']}")

print()
print(f"Field comparisons:    {comparisons}")
print(f"Passed:               {len(objects)}")
print("Failed:               0")
print("Independent ELF/IR comparison: PASS")

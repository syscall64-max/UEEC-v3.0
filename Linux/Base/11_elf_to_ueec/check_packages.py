from pathlib import Path
from tempfile import TemporaryDirectory
import struct
import subprocess

converter = Path("./elf_to_ueec").resolve()

passed = 0


def report(name):
    global passed
    passed += 1
    print(f"{name:47} PASS")


def elf_sections(data):

    assert data[:6] == b"\x7fELF\x02\x01"

    shoff = struct.unpack_from("<Q", data, 40)[0]

    entry_size, count, names_index = \
        struct.unpack_from("<HHH", data, 58)

    headers = [
        struct.unpack_from(
            "<IIQQQQIIQQ",
            data,
            shoff + i * entry_size
        )
        for i in range(count)
    ]

    names_header = headers[names_index]

    names = data[
        names_header[4]:
        names_header[4] + names_header[5]
    ]

    def get_name(offset):
        end = names.index(b"\0", offset)
        return names[offset:end].decode("ascii")

    return {
        get_name(header[0]): (i, header)
        for i, header in enumerate(headers)
    }, headers


def section_data(data, header):
    return data[header[4]:header[4] + header[5]]


def elf_symbols(data, sections, headers):

    _, table = sections[".symtab"]

    strings = section_data(
        data, headers[table[6]]
    )

    symbols = []

    for offset in range(
        table[4],
        table[4] + table[5],
        table[9]
    ):

        name, info, other, shndx, value, size = \
            struct.unpack_from("<IBBHQQ", data, offset)

        end = strings.index(b"\0", name)

        symbols.append((
            strings[name:end],
            info,
            other,
            shndx,
            value,
            size
        ))

    return symbols


def expected_container(name, library, sections):

    count = len(sections)

    metadata_size = (
        10 + 6
        + 6 * count
        + 6 * (count + 1)
        + 1 + 2
        + len(name)
    )

    package = (
        (1 << 2) |
        ((1 << 4) if library else (1 << 3)) |
        (10 << 15) |
        (2 << 27) |
        (2 << 31) |
        (count << 42)
    )

    return (
        b"UEEC"
        + bytes([1, 0])
        + struct.pack("<HH", 1, 1)
        + package.to_bytes(6, "little")
        + b"".join(
            struct.pack("<HI", 0, i + 1)
            for i in range(count)
        )
        + struct.pack(
            "<HHH",
            0,
            metadata_size,
            metadata_size
        )
        + b"".join(
            struct.pack("<HHH", kind, size, size)
            for kind, size, payload in sections
        )
        + bytes([len(name)])
        + struct.pack("<H", 0)
        + name
        + b"".join(
            payload
            for kind, size, payload in sections
        )
    )


# Independent EXPORT verification.

library_elf = Path("fixture_library.o").read_bytes()

sections, headers = elf_sections(library_elf)

text_index, text_header = sections[".text"]

library_code = section_data(
    library_elf, text_header
)

symbols = elf_symbols(
    library_elf, sections, headers
)

exports = {}

for name, info, other, shndx, value, size in symbols:

    if (
        info == 0x12
        and other == 0
        and shndx == text_index
        and name in (b"add", b"multiply")
    ):
        exports[name] = value

assert set(exports) == {b"add", b"multiply"}

names = sorted(exports)

export_payload = bytearray(
    struct.pack("<HHHH", 0, 1, 0, len(names))
)

name_blob = bytearray()

for name in names:

    export_payload += struct.pack(
        "<HHH",
        len(name) << 5,
        exports[name],
        len(name_blob)
    )

    name_blob += name

export_payload += name_blob

library_expected = expected_container(
    b"math", True,
    [
        (1, len(library_code), library_code),
        (6, len(export_payload), bytes(export_payload))
    ]
)

assert Path("libmath.ueec").read_bytes() == library_expected

report("Independent ELF-to-EXPORT comparison")


# Independent IMPORT verification.

app_elf = Path("fixture_import.o").read_bytes()

sections, headers = elf_sections(app_elf)

app_code = section_data(
    app_elf, sections[".text"][1]
)

app_data = section_data(
    app_elf, sections[".data"][1]
)

rela = sections[".rela.data"][1]

symbols = elf_symbols(
    app_elf, sections, headers
)

imports = []

for offset, info, addend in struct.iter_unpack(
    "<QQq", section_data(app_elf, rela)
):

    name, _, _, shndx, _, _ = symbols[info >> 32]

    assert info & 0xffffffff == 1
    assert addend == 0
    assert shndx == 0
    assert name in exports

    imports.append((offset, name))

assert len(imports) == 2

import_payload = bytearray(
    struct.pack("<HHH", 0, 0, 1)
)

import_payload += struct.pack("<H", 4) + b"math"

import_payload += struct.pack("<H", len(imports))

for offset, name in imports:

    import_payload += struct.pack(
        "<BHHH",
        0,
        1,
        offset,
        len(name)
    )

    import_payload += name

assert len(app_data) == 16

app_expected = expected_container(
    b"app", False,
    [
        (1, len(app_code), app_code),
        (2, len(app_data), bytes(len(app_data))),
        (7, len(import_payload), bytes(import_payload))
    ]
)

assert Path("app.ueec").read_bytes() == app_expected

report("Independent ELF-to-IMPORT comparison")

for offset, name in imports:

    print(
        f"  INIT_DATA + {offset}"
        f" -> math::{name.decode()}"
        f" -> CODE + {exports[name]}"
    )

report("IMPORT and EXPORT names match")


# Independent UNINIT_DATA verification.

bss_elf = Path("fixture_bss_abs64.o").read_bytes()

sections, headers = elf_sections(bss_elf)

bss_code = section_data(
    bss_elf, sections[".text"][1]
)

bss_header = sections[".bss"][1]

assert bss_header[1] == 8
assert bss_header[5] == 4096

bss_expected = expected_container(
    b"bss", False,
    [
        (1, len(bss_code), bss_code),
        (2, 16, struct.pack("<QQ", 0, 31)),
        (3, 4096, b""),
        (5, 12, bytes.fromhex(
            "00 00 00 00 "
            "41 00 02 00 "
            "00 10 08 10"
        ))
    ]
)

assert Path("fixture_bss_abs64.ueec").read_bytes() \
    == bss_expected

report("Independent UNINIT_DATA comparison")


# Converter regression.

def invoke(arguments):

    return subprocess.run(
        [
            str(converter),
            "--linux-x86_64",
            *map(str, arguments)
        ],
        capture_output=True,
        text=True,
        timeout=10
    )


with TemporaryDirectory(
    prefix="ueec-packages-"
) as directory:

    root = Path(directory)

    output = root / "library.ueec"

    result = invoke([
        "--library",
        "fixture_library.o",
        output,
        "math",
        "add", "multiply"
    ])

    assert result.returncode == 0, result.stderr
    assert output.read_bytes() == library_expected

    report("Export selection order independence")

    output = root / "application.ueec"

    result = invoke([
        "--import", "math",
        "fixture_import.o",
        output,
        "app",
        "multiply", "add"
    ])

    assert result.returncode == 0, result.stderr
    assert output.read_bytes() == app_expected

    report("Import selection order independence")

    output = root / "bss.ueec"

    result = invoke([
        "fixture_bss_abs64.o",
        output,
        "bss"
    ])

    assert result.returncode == 0, result.stderr
    assert output.read_bytes() == bss_expected

    report("UNINIT_DATA deterministic regeneration")

    output = root / "rejected.ueec"

    def reject(label, arguments):

        result = invoke(arguments)

        assert result.returncode != 0, label
        assert not output.exists(), label

        report(label)

    def library_args(*names):

        return [
            "--library", "fixture_library.o",
            output, "math", *names
        ]

    def import_args(*names):

        return [
            "--import", "math",
            "fixture_import.o",
            output, "app", *names
        ]

    reject(
        "Unknown export rejected",
        library_args("missing")
    )

    reject(
        "Duplicate export rejected",
        library_args("add", "add")
    )

    reject(
        "Library without explicit exports rejected",
        library_args()
    )

    reject(
        "Library object in program mode rejected",
        ["fixture_library.o", output, "math"]
    )

    reject(
        "Undeclared import rejected",
        import_args("add")
    )

    reject(
        "Unused import declaration rejected",
        import_args("add", "multiply", "missing")
    )

    reject(
        "Duplicate import declaration rejected",
        import_args("add", "add", "multiply")
    )

    reject(
        "Implicit dependency rejected",
        ["fixture_import.o", output, "app"]
    )

    candidate = root / "malformed.o"

    def reject_mutation(label, fmt, offset, value):

        modified = bytearray(app_elf)

        struct.pack_into(
            fmt, modified, offset, value
        )

        candidate.write_bytes(modified)

        reject(label, [
            "--import", "math",
            candidate, output, "app",
            "add", "multiply"
        ])

    reject_mutation(
        "Import with nonzero addend rejected",
        "<q", rela[4] + 16, 1
    )

    reject_mutation(
        "Unaligned import slot rejected",
        "<Q", rela[4], 1
    )

    reject_mutation(
        "Duplicate import slot rejected",
        "<Q", rela[4] + 24, 0
    )

    reject_mutation(
        "Out-of-bounds import slot rejected",
        "<Q", rela[4] + 24, 16
    )

assert Path("fixture_library.o").read_bytes() == library_elf
assert Path("fixture_import.o").read_bytes() == app_elf
assert Path("fixture_bss_abs64.o").read_bytes() == bss_elf

assert Path("libmath.ueec").read_bytes() == library_expected
assert Path("app.ueec").read_bytes() == app_expected
assert Path("fixture_bss_abs64.ueec").read_bytes() == bss_expected

report("All reference artifacts preserved")

print()
print(f"Passed: {passed}")
print("Failed: 0")
print("Stage 11 package regression: PASS")

from pathlib import Path
from tempfile import TemporaryDirectory
import struct
import subprocess

inspector = Path("./ueec_metadata_info").resolve()
reference = Path("../11_elf_to_ueec")

fixtures = {
    "exit.ueec": (0, 0, 0, 0),
    "fixture_abs64_pair.ueec": (2, 0, 0, 0),
    "fixture_bss_abs64.ueec": (2, 0, 0, 0),
    "libmath.ueec": (0, 2, 0, 0),
    "app.ueec": (0, 0, 1, 2),
    "mixed.ueec": (1, 0, 1, 2)
}

originals = {
    name: (reference / name).read_bytes()
    for name in fixtures
}

positive = 0
prefixes = 0
targeted = 0
unsupported = 0


def invoke(path):

    return subprocess.run(
        [str(inspector), str(path)],
        capture_output=True,
        text=True,
        timeout=10
    )


def check_valid(path, expected):

    result = invoke(path)

    assert result.returncode == 0, (
        path, result.returncode, result.stderr
    )

    r, e, libraries, i = expected

    required = [
        f"Relocations:      {r}",
        f"Exports:          {e}",
        f"Import libraries: {libraries}",
        f"Imports:          {i}",
        "Container metadata validation: PASS"
    ]

    lines = result.stdout.splitlines()

    assert all(line in lines for line in required)

    return result.stdout


def section_offsets(data):

    assert data[:6] == b"UEEC\x01\x00"

    packages, names = struct.unpack_from(
        "<HH", data, 6
    )

    words = [
        int.from_bytes(
            data[10 + i * 6:16 + i * 6],
            "little"
        )
        for i in range(packages)
    ]

    mapping_count = sum(
        (word >> 42) & 63
        for word in words
    )

    mapping_base = 10 + packages * 6

    mappings = [
        struct.unpack_from(
            "<HI", data, mapping_base + i * 6
        )
        for i in range(mapping_count)
    ]

    section_count = 1 + max(
        (section for _, section in mappings),
        default=0
    )

    sh_base = mapping_base + mapping_count * 6

    cursor = 0
    result = {}

    for i in range(section_count):

        kind, section_size, data_size = (
            struct.unpack_from(
                "<HHH", data, sh_base + i * 6
            )
        )

        assert kind not in result

        result[kind] = (
            cursor, section_size, data_size
        )

        if kind not in (3, 10, 11):
            cursor += section_size

    assert cursor == len(data)

    return result


def replace16(data, offset, value):

    result = bytearray(data)

    struct.pack_into(
        "<H", result, offset, value
    )

    return result


def replace8(data, offset, value):

    result = bytearray(data)
    result[offset] = value

    return result


def mixed_mutations(data):

    sections = section_offsets(data)

    init = sections[2][0]
    reloc = sections[5][0]
    imp = sections[7][0]

    yield (
        "Unsupported relocation format",
        replace16(data, reloc, 1),
        "UEEC_META_UNSUPPORTED_FORMAT"
    )

    yield (
        "Unsupported relocation design",
        replace16(data, reloc + 2, 1),
        "UEEC_META_UNSUPPORTED_DESIGN"
    )

    yield (
        "Unsupported count width",
        replace8(data, reloc + 5, 0x0c),
        "UEEC_META_UNSUPPORTED_COUNT_WIDTH"
    )

    yield (
        "Zero relocation count",
        replace16(data, reloc + 6, 0),
        "UEEC_META_INVALID_COUNT"
    )

    yield (
        "Excessive relocation count",
        replace16(data, reloc + 6, 2),
        "UEEC_META_TRUNCATED"
    )

    yield (
        "Unsupported relocation type",
        replace8(data, reloc + 9, 0x20),
        "UEEC_META_UNSUPPORTED_RELOCATION_TYPE"
    )

    yield (
        "Missing relocation target",
        replace8(data, reloc + 4, 0x3f),
        "UEEC_META_INVALID_SECTION"
    )

    yield (
        "Relocation outside target",
        replace16(data, reloc + 8, 0x1011),
        "UEEC_META_INVALID_OFFSET"
    )

    yield (
        "Invalid section-relative value",
        replace8(data, init, 7),
        "UEEC_META_INVALID_OFFSET"
    )

    yield (
        "RELOCATION and IMPORT partial overlap",
        replace16(data, reloc + 8, 0x1004),
        "UEEC_META_PATCH_OVERLAP"
    )

    yield (
        "Zero import libraries",
        replace16(data, imp + 4, 0),
        "UEEC_META_INVALID_COUNT"
    )

    yield (
        "Empty library name",
        replace16(data, imp + 6, 0),
        "UEEC_META_INVALID_NAME_LENGTH"
    )

    yield (
        "Embedded NUL in library name",
        replace8(data, imp + 8, 0),
        "UEEC_META_INVALID_NAME_DATA"
    )

    yield (
        "Empty import library",
        replace16(data, imp + 12, 0),
        "UEEC_META_INVALID_COUNT"
    )

    yield (
        "Invalid import kind",
        replace8(data, imp + 14, 2),
        "UEEC_META_INVALID_IMPORT_KIND"
    )

    yield (
        "Invalid import section index",
        replace16(data, imp + 15, 32),
        "UEEC_META_INVALID_SECTION"
    )

    yield (
        "Import points to metadata",
        replace16(data, imp + 15, 3),
        "UEEC_META_INVALID_SECTION_TYPE"
    )

    yield (
        "Unaligned import destination",
        replace16(data, imp + 17, 4),
        "UEEC_META_MISALIGNED_SLOT"
    )

    yield (
        "Import outside target",
        replace16(data, imp + 17, 24),
        "UEEC_META_INVALID_OFFSET"
    )

    yield (
        "Duplicate import slots",
        replace16(data, imp + 27, 8),
        "UEEC_META_DUPLICATE_SLOT"
    )

    yield (
        "RELOCATION and IMPORT exact overlap",
        replace16(data, imp + 17, 0),
        "UEEC_META_PATCH_OVERLAP"
    )

    yield (
        "Empty imported symbol name",
        replace16(data, imp + 19, 0),
        "UEEC_META_INVALID_NAME_LENGTH"
    )

    yield (
        "Embedded NUL in imported symbol",
        replace8(data, imp + 21, 0),
        "UEEC_META_INVALID_NAME_DATA"
    )

    yield (
        "Excessive import symbol length",
        replace16(data, imp + 19, 255),
        "UEEC_META_TRUNCATED"
    )


def export_mutations(data):

    exp = section_offsets(data)[6][0]

    yield (
        "Export repeated format mismatch",
        replace16(data, exp + 4, 1),
        "UEEC_META_FORMAT_MISMATCH"
    )

    yield (
        "Export name offset outside blob",
        replace16(data, exp + 12, 65535),
        "UEEC_META_INVALID_NAME_OFFSET"
    )

    yield (
        "Empty export name",
        replace16(data, exp + 8, 0),
        "UEEC_META_INVALID_NAME_LENGTH"
    )

    yield (
        "Embedded NUL in export name",
        replace8(data, exp + 20, 0),
        "UEEC_META_INVALID_NAME_DATA"
    )

    yield (
        "Export outside CODE",
        replace16(data, exp + 10, 22),
        "UEEC_META_INVALID_OFFSET"
    )

    duplicate = replace16(
        data, exp + 14, 0x60
    )

    duplicate = replace16(
        duplicate, exp + 18, 0
    )

    yield (
        "Duplicate export names",
        duplicate,
        "UEEC_META_DUPLICATE_NAME"
    )

    unsorted = bytearray(data)

    unsorted[exp + 8:exp + 14] = (
        data[exp + 14:exp + 20]
    )

    unsorted[exp + 14:exp + 20] = (
        data[exp + 8:exp + 14]
    )

    yield (
        "Unsorted export names",
        unsorted,
        "UEEC_META_UNSORTED_NAMES"
    )


def big_endian_mixed():

    data = originals["mixed.ueec"]

    assert len(data) == 179

    package_word = int.from_bytes(
        data[10:16], "little"
    )

    headers = [
        (0, 90, 90),
        (1, 9, 9),
        (4, 7, 7),
        (2, 24, 24),
        (5, 10, 10),
        (7, 39, 39)
    ]

    result = (
        b"UEEC"
        + bytes([0x81, 0])
        + struct.pack(">HH", 1, 1)
        + package_word.to_bytes(6, "big")
        + b"".join(
            struct.pack(">HI", 0, i)
            for i in range(1, 6)
        )
        + b"".join(
            struct.pack(">HHH", *header)
            for header in headers
        )
        + bytes([5])
        + struct.pack(">H", 0)
        + b"mixed"

        # Preserve target code and data byte order.
        + data[90:130]

        + struct.pack(
            ">HHHHH", 0, 0, 0x22, 1, 0x1000
        )
        + struct.pack(">HHH", 0, 0, 1)
        + struct.pack(">H", 4)
        + b"math"
        + struct.pack(">H", 2)
        + struct.pack(">BHHH", 0, 2, 8, 3)
        + b"add"
        + struct.pack(">BHHH", 0, 2, 16, 8)
        + b"multiply"
    )

    assert len(result) == len(data)

    return result


with TemporaryDirectory(
    prefix="ueec-stage12-metadata-"
) as directory:

    candidate = Path(directory) / "candidate.ueec"

    for name, expected in fixtures.items():

        output = check_valid(
            reference / name,
            expected
        )

        positive += 1

        if name == "mixed.ueec":

            assert (
                "ABS64 target=3 offset=0 source=2"
                in output
            )

            assert (
                'IMPORT "add" section=3 offset=8'
                in output
            )

            assert (
                'IMPORT "multiply" section=3 offset=16'
                in output
            )

        if name == "libmath.ueec":

            assert (
                'EXPORT "add" section=1 offset=0'
                in output
            )

            assert (
                'EXPORT "multiply" section=1 offset=16'
                in output
            )

        for length in range(len(originals[name])):

            candidate.write_bytes(
                originals[name][:length]
            )

            result = invoke(candidate)

            assert result.returncode == 1, (
                name, length,
                result.returncode, result.stderr
            )

            assert result.stderr.startswith(
                "UEEC base error:"
            )

            prefixes += 1

        print(
            f"{name}: PASS "
            f"({len(originals[name])} truncated prefixes)"
        )

    mutations = list(
        mixed_mutations(originals["mixed.ueec"])
    )

    mutations += list(
        export_mutations(originals["libmath.ueec"])
    )

    for label, data, status in mutations:

        candidate.write_bytes(data)

        result = invoke(candidate)

        assert result.returncode == 1, (
            label, result.returncode
        )

        assert result.stderr.startswith(
            "UEEC metadata error:"
        ), (label, result.stderr)

        assert status in result.stderr, (
            label, status, result.stderr
        )

        targeted += 1
        print(f"{label}: PASS")

    candidate.write_bytes(big_endian_mixed())

    output = check_valid(
        candidate, (1, 0, 1, 2)
    )

    assert "Byte order: Big Endian" in output

    positive += 1

    print("Independent Big Endian metadata: PASS")

    for endian in ("le", "be"):

        path = Path(
            "../10_container_format/"
            f"roundtrip.16.{endian}.ueec"
        )

        result = invoke(path)

        assert result.returncode == 2

        assert result.stdout.count(
            "Metadata validation: UNSUPPORTED TARGET"
        ) == 2

        unsupported += 1

        print(f"Unsupported profile {endian}: PASS")


for name, original in originals.items():

    assert (reference / name).read_bytes() == original

print()
print(f"Positive controls:   {positive}")
print(f"Truncated prefixes:  {prefixes}")
print(f"Targeted mutations:  {targeted}")
print(f"Unsupported profiles:{unsupported}")
print(f"Passed: {positive + prefixes + targeted + unsupported}")
print("Failed: 0")
print("Stage 12 metadata regression: PASS")

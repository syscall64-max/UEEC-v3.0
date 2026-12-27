from pathlib import Path
from tempfile import TemporaryDirectory
import struct
import subprocess

converter = Path("./elf_to_ueec").resolve()

source = Path("fixture_abs64_pair.o").resolve()
reference = Path("fixture_abs64_pair.ueec").resolve()

original = source.read_bytes()
reference_data = reference.read_bytes()

code = Path("../00_exit/exit.bin").read_bytes()

passed = 0


def report(name):
    global passed
    passed += 1
    print(f"{name:44} PASS")


def invoke(candidate, output):
    return subprocess.run(
        [
            str(converter),
            "--linux-x86_64",
            str(candidate),
            str(output),
            "abs64"
        ],
        capture_output=True,
        text=True,
        timeout=10
    )


def expected_container(addend):
    package = (
        (1 << 2) |
        (1 << 3) |
        (10 << 15) |
        (2 << 27) |
        (2 << 31) |
        (4 << 42)
    )

    headers = [
        (0, 78, 78),
        (1, 9, 9),
        (4, 7, 7),
        (2, 16, 16),
        (5, 12, 12)
    ]

    return (
        b"UEEC"
        + bytes([1, 0])
        + struct.pack("<HH", 1, 1)
        + package.to_bytes(6, "little")
        + b"".join(
            struct.pack("<HI", 0, i)
            for i in range(1, 5)
        )
        + b"".join(
            struct.pack("<HHH", *header)
            for header in headers
        )
        + bytes([5])
        + struct.pack("<H", 0)
        + b"abs64"
        + code
        + b"Hello\n\0"
        + struct.pack("<QQ", 0, addend)
        + bytes.fromhex(
            "00 00 00 00 "
            "22 00 02 00 "
            "00 10 08 10"
        )
    )


assert original[:6] == b"\x7fELF\x02\x01"

shoff = struct.unpack_from(
    "<Q", original, 40
)[0]

shentsize, shnum = struct.unpack_from(
    "<HH", original, 58
)

rela_offset = None

for i in range(shnum):

    pos = shoff + i * shentsize

    section_type = struct.unpack_from(
        "<I", original, pos + 4
    )[0]

    if section_type == 4:

        assert rela_offset is None

        rela_offset, rela_size = struct.unpack_from(
            "<QQ", original, pos + 24
        )

        assert rela_size == 48

assert rela_offset is not None

first = struct.unpack_from(
    "<QQq", original, rela_offset
)

second = struct.unpack_from(
    "<QQq", original, rela_offset + 24
)

assert first[0] == 0
assert second[0] == 8

assert first[1] & 0xffffffff == 1
assert second[1] & 0xffffffff == 1

assert first[2] == 0
assert second[2] == 2

assert reference_data == expected_container(2)

report("Complete independent container comparison")

with TemporaryDirectory(
    prefix="ueec-abs64-"
) as directory:

    root = Path(directory)

    candidate = root / "candidate.o"
    output = root / "output.ueec"

    result = invoke(source, output)

    assert result.returncode == 0, result.stderr
    assert output.read_bytes() == reference_data

    report("Deterministic regeneration")

    result = invoke(source, output)

    assert result.returncode != 0
    assert output.read_bytes() == reference_data

    report("Existing output preserved")

    output.unlink()

    modified = bytearray(original)

    struct.pack_into(
        "<q", modified,
        rela_offset + 24 + 16,
        4
    )

    candidate.write_bytes(modified)

    result = invoke(candidate, output)

    assert result.returncode == 0, result.stderr
    assert output.read_bytes() == expected_container(4)

    report("Nonzero addend conversion")

    output.unlink()

    def reject(label, fmt, offset, value):

        modified = bytearray(original)

        struct.pack_into(
            fmt, modified, offset, value
        )

        candidate.write_bytes(modified)

        result = invoke(candidate, output)

        assert result.returncode != 0, label
        assert not output.exists(), label

        report(label)

    reject(
        "Unsupported relocation type",
        "<Q",
        rela_offset + 8,
        (first[1] & ~0xffffffff) | 2
    )

    reject(
        "Undefined relocation symbol",
        "<Q",
        rela_offset + 8,
        1
    )

    reject(
        "Duplicate relocation offset",
        "<Q",
        rela_offset + 24,
        0
    )

    reject(
        "Overlapping relocation fields",
        "<Q",
        rela_offset + 24,
        4
    )

    reject(
        "Relocation field outside section",
        "<Q",
        rela_offset + 24,
        9
    )

    reject(
        "Negative section-relative addend",
        "<q",
        rela_offset + 16,
        -1
    )

    reject(
        "Addend at end of source section",
        "<q",
        rela_offset + 16,
        7
    )

    reject(
        "Excessive positive addend",
        "<q",
        rela_offset + 16,
        (1 << 63) - 1
    )

    reject(
        "Minimum signed addend",
        "<q",
        rela_offset + 16,
        -(1 << 63)
    )

assert source.read_bytes() == original
assert reference.read_bytes() == reference_data

report("Reference artifacts preserved")

print()
print(f"Passed: {passed}")
print("Failed: 0")
print("Stage 11-B ABS64 regression: PASS")

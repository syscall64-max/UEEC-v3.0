from pathlib import Path
from tempfile import TemporaryDirectory
import struct
import subprocess

converter = Path("./elf_to_ueec").resolve()
source = Path("fixture_mixed.o").resolve()
reference = Path("mixed.ueec").resolve()

original = source.read_bytes()
expected = reference.read_bytes()

passed = 0


def report(name):
    global passed
    passed += 1
    print(f"{name:48} PASS")


def invoke(path, output, names=("add", "multiply")):
    return subprocess.run(
        [
            str(converter),
            "--linux-x86_64",
            "--import", "math",
            str(path),
            str(output),
            "mixed",
            *names
        ],
        capture_output=True,
        text=True,
        timeout=10
    )


assert original[:6] == b"\x7fELF\x02\x01"

shoff = struct.unpack_from("<Q", original, 40)[0]
shentsize, shnum = struct.unpack_from(
    "<HH", original, 58
)

rela = []

for i in range(shnum):

    pos = shoff + i * shentsize

    section_type = struct.unpack_from(
        "<I", original, pos + 4
    )[0]

    if section_type == 4:

        offset, size = struct.unpack_from(
            "<QQ", original, pos + 24
        )

        assert size == 72

        rela.append(offset)

assert len(rela) == 1

offset = rela[0]

records = [
    struct.unpack_from(
        "<QQq", original, offset + i * 24
    )
    for i in range(3)
]

assert [r[0] for r in records] == [0, 8, 16]
assert [r[2] for r in records] == [2, 0, 0]
assert all((r[1] & 0xffffffff) == 1 for r in records)

package = (
    (1 << 2) |
    (1 << 3) |
    (10 << 15) |
    (2 << 27) |
    (2 << 31) |
    (5 << 42)
)

headers = [
    (0, 90, 90),
    (1, 9, 9),
    (4, 7, 7),
    (2, 24, 24),
    (5, 10, 10),
    (7, 39, 39)
]

independent = (
    b"UEEC"
    + bytes([1, 0])
    + struct.pack("<HH", 1, 1)
    + package.to_bytes(6, "little")
    + b"".join(
        struct.pack("<HI", 0, i)
        for i in range(1, 6)
    )
    + b"".join(
        struct.pack("<HHH", *header)
        for header in headers
    )
    + bytes([5])
    + struct.pack("<H", 0)
    + b"mixed"
    + Path("../00_exit/exit.bin").read_bytes()
    + b"Hello\n\0"
    + struct.pack("<QQQ", 2, 0, 0)
    + bytes.fromhex(
        "00 00 00 00 "
        "22 00 01 00 "
        "00 10"
    )
    + struct.pack("<HHH", 0, 0, 1)
    + struct.pack("<H", 4)
    + b"math"
    + struct.pack("<H", 2)
    + struct.pack("<BHHH", 0, 2, 8, 3)
    + b"add"
    + struct.pack("<BHHH", 0, 2, 16, 8)
    + b"multiply"
)

assert len(independent) == 179
assert expected == independent

report("Independent mixed container comparison")

with TemporaryDirectory(
    prefix="ueec-mixed-"
) as directory:

    root = Path(directory)
    candidate = root / "candidate.o"
    output = root / "output.ueec"

    result = invoke(source, output)

    assert result.returncode == 0, result.stderr
    assert output.read_bytes() == expected

    report("Deterministic regeneration")

    result = invoke(source, output)

    assert result.returncode > 0
    assert output.read_bytes() == expected

    report("Existing output preserved")

    output.unlink()

    def reject(label, fmt, position, value):

        modified = bytearray(original)

        struct.pack_into(
            fmt, modified, position, value
        )

        candidate.write_bytes(modified)

        result = invoke(candidate, output)

        assert result.returncode > 0, label
        assert not output.exists(), label

        report(label)

    reject(
        "Local and import identical destinations",
        "<Q", offset, 8
    )

    reject(
        "Local and import partially overlap",
        "<Q", offset, 4
    )

    reject(
        "Local overlaps two import slots",
        "<Q", offset, 12
    )

    reject(
        "Import overlaps local destination",
        "<Q", offset + 24, 0
    )

    reject(
        "Duplicate import destinations",
        "<Q", offset + 48, 8
    )

    reject(
        "Invalid local relocation type",
        "<Q", offset + 8,
        (records[0][1] & ~0xffffffff) | 2
    )

    reject(
        "Invalid import relocation type",
        "<Q", offset + 24 + 8,
        (records[1][1] & ~0xffffffff) | 2
    )

    reject(
        "Nonzero import addend",
        "<q", offset + 24 + 16, 1
    )

    reject(
        "Negative local addend",
        "<q", offset + 16, -1
    )

    reject(
        "Local destination outside section",
        "<Q", offset, 24
    )

    reject(
        "Import destination outside section",
        "<Q", offset + 48, 24
    )

    result = invoke(
        source, output, ("add",)
    )

    assert result.returncode > 0
    assert not output.exists()

    report("Undeclared mixed import rejected")

    result = invoke(
        source, output,
        ("add", "multiply", "unknown")
    )

    assert result.returncode > 0
    assert not output.exists()

    report("Unused import declaration rejected")

assert source.read_bytes() == original
assert reference.read_bytes() == expected

report("Reference artifacts preserved")

print()
print(f"Passed: {passed}")
print("Failed: 0")
print("Stage 11 mixed regression: PASS")

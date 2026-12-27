from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess
import struct

converter = Path("./elf_to_ueec").resolve()

source = Path("../00_exit/exit.o").resolve()
original = Path("../00_exit/exit.bin").read_bytes()
reference = Path("exit.ueec").read_bytes()

passed = 0


def report(name):
    global passed
    passed += 1
    print(f"{name:42} PASS")


def invoke(source_path, output, name="exit"):
    return subprocess.run(
        [
            str(converter),
            "--linux-x86_64",
            str(source_path),
            str(output),
            name
        ],
        capture_output=True,
        text=True,
        timeout=10
    )


def expected_container(name):
    name_bytes = name.encode("ascii")

    metadata_size = 37 + len(name_bytes)

    package = (
        (1 << 2) |
        (1 << 3) |
        (10 << 15) |
        (2 << 27) |
        (2 << 31) |
        (1 << 42)
    )

    return (
        b"UEEC"
        + bytes([1, 0])
        + struct.pack("<HH", 1, 1)
        + package.to_bytes(6, "little")
        + struct.pack("<HI", 0, 1)
        + struct.pack(
            "<HHH",
            0,
            metadata_size,
            metadata_size
        )
        + struct.pack(
            "<HHH",
            1,
            len(original),
            len(original)
        )
        + bytes([len(name_bytes)])
        + struct.pack("<H", 0)
        + name_bytes
        + original
    )


with TemporaryDirectory(
    prefix="ueec-stage11-"
) as directory:

    root = Path(directory)

    for name in ("exit", "x", "a" * 255):

        output = root / f"positive-{len(name)}.ueec"

        result = invoke(source, output, name)

        assert result.returncode == 0, result.stderr

        assert output.read_bytes() == expected_container(name)

        report(f"Positive name length {len(name)}")

    assert reference == expected_container("exit")
    report("Independent reference comparison")

    existing = root / "existing.ueec"
    existing.write_bytes(b"preserve")

    result = invoke(source, existing)

    assert result.returncode != 0
    assert existing.read_bytes() == b"preserve"

    report("Existing output preserved")

    def reject(label, candidate, name="exit"):

        output = root / "rejected.ueec"

        result = invoke(candidate, output, name)

        assert result.returncode != 0, label
        assert not output.exists(), label

        report(label)

    reject("Empty package name", source, "")
    reject("Excessive package name", source, "a" * 256)

    reject(
        "Unsupported i386 target",
        "../07_multi_architecture/reloc.i386.o"
    )

    reject(
        "Unresolved relocations",
        "../07_multi_architecture/reloc.x86_64.o"
    )

    reject(
        "Missing input file",
        root / "missing.o"
    )

    reject(
        "UEEC input instead of ELF",
        Path("exit.ueec").resolve()
    )

    data = source.read_bytes()

    candidate = root / "candidate.o"

    candidate.write_bytes(b"")
    reject("Empty input", candidate)

    candidate.write_bytes(data[:16])
    reject("Truncated ELF", candidate)

    candidate.write_bytes(b"\0" + data[1:])
    reject("Invalid ELF magic", candidate)

    modified = bytearray(data)
    modified[16:18] = struct.pack("<H", 2)

    candidate.write_bytes(modified)
    reject("ET_EXEC rejected", candidate)

    assert data.count(b"_start\0") == 1

    candidate.write_bytes(
        data.replace(b"_start\0", b"_other\0")
    )

    reject("Missing _start symbol", candidate)

print()
print(f"Passed: {passed}")
print("Failed: 0")
print("Stage 11-A regression: PASS")

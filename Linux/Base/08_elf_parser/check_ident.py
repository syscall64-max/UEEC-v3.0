from pathlib import Path
import os
import subprocess

ROOT = Path(__file__).resolve().parent

FIXTURES = ROOT.parent / "07_multi_architecture"
PARSER = ROOT / "elf_info"

environment = dict(os.environ)
environment["LC_ALL"] = "C"

objects = sorted(FIXTURES.glob("*.o"))

if len(objects) != 38:
    raise SystemExit("Unexpected ELF object count")

passed = 0

for path in objects:
    reference = subprocess.run(
        ["readelf", "-h", str(path)],
        capture_output=True,
        text=True,
        check=True,
        env=environment
    ).stdout

    magic_line = next(
        line for line in reference.splitlines()
        if line.strip().startswith("Magic:")
    )

    ident = bytes.fromhex(
        magic_line.split(":", 1)[1]
    )

    if len(ident) != 16:
        raise SystemExit(
            f"{path.name}: Invalid reference size"
        )

    output = subprocess.run(
        [str(PARSER), str(path)],
        capture_output=True,
        text=True,
        check=True,
        env=environment
    ).stdout

    actual = dict(
        line.split(": ", 1)
        for line in output.splitlines()
        if ": " in line
    )

    expected = {
        "Magic": "7F 45 4C 46",
        "Class": {
            1: "ELF32",
            2: "ELF64"
        }[ident[4]],
        "Encoding": {
            1: "Little Endian",
            2: "Big Endian"
        }[ident[5]],
        "Version": str(ident[6]),
        "OS/ABI": str(ident[7]),
        "ABI Version": str(ident[8]),
        "Identification validation": "PASS"
    }

    for field, value in expected.items():
        if actual.get(field) != value:
            raise SystemExit(
                f"{path.name}: {field}: FAIL"
            )

    print(f"{path.name:<32} PASS")
    passed += 1

print()
print(f"Passed: {passed}")
print("Failed: 0")
print(f"Total:  {len(objects)}")

from pathlib import Path
import os
import subprocess

ROOT = Path(__file__).resolve().parent
BASE = ROOT.parent

objects = sorted(
    (BASE / "07_multi_architecture").glob("*.o")
)

executables = sorted(
    (BASE / "05_relocations").glob("*.elf")
)

executables += sorted(
    (BASE / "06_multiple_objects").glob("*.elf")
)

if len(objects) != 38 or len(executables) != 9:
    raise SystemExit("Unexpected reference file count")

environment = dict(os.environ)
environment["LC_ALL"] = "C"

machines = {
    "Intel 80386": 3,
    "ARM": 40,
    "Advanced Micro Devices X86-64": 62,
    "AArch64": 183,
    "RISC-V": 243
}

types = {
    "REL": 1,
    "EXEC": 2,
    "DYN": 3
}

numeric_fields = {
    "Entry": "Entry point address",
    "Program header offset": "Start of program headers",
    "Section header offset": "Start of section headers",
    "Flags": "Flags",
    "ELF header size": "Size of this header",
    "Program header entry size": "Size of program headers",
    "Program header count": "Number of program headers",
    "Section header entry size": "Size of section headers",
    "Section header count": "Number of section headers",
    "Section name table index": "Section header string table index"
}


def fields(output):
    return dict(
        (key.strip(), value.strip())
        for key, value in (
            line.split(":", 1)
            for line in output.splitlines()
            if ":" in line
        )
    )


def number(value):
    return int(value.split()[0].rstrip(","), 0)


passed = 0

for path in objects + executables:
    reference = fields(
        subprocess.run(
            ["readelf", "-h", str(path)],
            capture_output=True,
            text=True,
            check=True,
            env=environment
        ).stdout
    )

    actual = fields(
        subprocess.run(
            [str(ROOT / "elf_header_info"), str(path)],
            capture_output=True,
            text=True,
            check=True,
            env=environment
        ).stdout
    )

    expected = {
        "Class": {
            "ELF32": 1,
            "ELF64": 2
        }[reference["Class"]],

        "Encoding": {
            "2's complement, little endian": 1,
            "2's complement, big endian": 2
        }[reference["Data"]],

        "Type": types[reference["Type"].split()[0]],

        "Machine": machines[reference["Machine"]],

        "Version": number(reference["Version"])
    }

    for target, source in numeric_fields.items():
        expected[target] = number(reference[source])

    for key, value in expected.items():
        if number(actual[key]) != value:
            raise SystemExit(
                f"{path.name}: {key}: FAIL"
            )

    if actual.get("Header validation") != "PASS":
        raise SystemExit(
            f"{path.name}: Validation failed"
        )

    print(f"{path.name:<35} PASS")
    passed += 1

print()
print(f"Passed: {passed}")
print("Failed: 0")
print(f"Total:  {len(objects) + len(executables)}")

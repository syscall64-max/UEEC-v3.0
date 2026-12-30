from pathlib import Path
import hashlib
import struct
import subprocess
import tempfile

base = Path(__file__).resolve().parent

stage11 = base.parent / "11_elf_to_ueec"
stage12 = base.parent / "12_ueec_metadata"

converter = stage11 / "elf_to_ueec"
linker = base / "ueec_link"
metadata_info = stage12 / "ueec_metadata_info"

passed = 0


def report(name, ok):
    global passed

    print(f"{name:58s} {'PASS' if ok else 'FAIL'}")

    if not ok:
        raise AssertionError(name)

    passed += 1


def run(arguments):
    result = subprocess.run(
        [str(argument) for argument in arguments],
        capture_output=True,
        text=True
    )

    if result.returncode != 0:
        raise RuntimeError(
            "\n".join([
                "Command failed:",
                " ".join(map(str, arguments)),
                result.stdout,
                result.stderr
            ])
        )

    return result.stdout


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def valid_elf(path):
    data = path.read_bytes()

    return (
        len(data) >= 64
        and data[:4] == b"\x7fELF"
        and data[4] == 2
        and data[5] == 1
        and struct.unpack_from("<H", data, 16)[0] == 1
        and struct.unpack_from("<H", data, 18)[0] == 62
    )


def main():
    modules = [
        (
            "app",
            stage11 / "fixture_import.c",
            ["--import", "math"],
            ["add", "multiply"]
        ),
        (
            "math",
            stage11 / "fixture_library.c",
            ["--library"],
            ["add", "multiply"]
        ),
        (
            "mixed",
            stage11 / "fixture_mixed.c",
            ["--import", "math"],
            ["add", "multiply"]
        ),
        (
            "stats_app",
            base / "fixture_stats_app.c",
            ["--import", "stats"],
            ["stats_counter", "stats_value"]
        ),
        (
            "stats",
            base / "fixture_stats.c",
            ["--library"],
            ["stats_counter", "stats_value"]
        )
    ]

    compiler_flags = [
        "-std=c17",
        "-m64",
        "-O2",
        "-Wall",
        "-Wextra",
        "-Wpedantic",
        "-Werror",
        "-ffreestanding",
        "-fno-pic",
        "-fno-pie",
        "-fno-common",
        "-fno-stack-protector",
        "-fno-asynchronous-unwind-tables",
        "-fno-unwind-tables",
        "-fno-lto",
        "-fcf-protection=none",
        "-fno-ident"
    ]

    with tempfile.TemporaryDirectory(
        prefix="ueec-stage15-compiler-"
    ) as directory:

        work = Path(directory)

        objects = []
        packages = []

        for name, source, options, symbols in modules:

            obj = work / f"{name}.o"
            package = work / f"{name}.ueec"

            run([
                "gcc",
                *compiler_flags,
                "-c",
                source,
                "-o",
                obj
            ])

            report(
                f"GCC ELF64 ET_REL: {name}",
                valid_elf(obj)
            )

            conversion = run([
                converter,
                "--linux-x86_64",
                *options,
                obj,
                package,
                name,
                *symbols
            ])

            report(
                f"Compiler-generated UEEC: {name}",
                package.is_file()
                and "Conversion: PASS" in conversion
            )

            objects.append(obj)
            packages.append(package)

        relocations = run([
            "readelf", "-rW", objects[3]
        ])

        report(
            "Compiler-generated external function relocation",
            "R_X86_64_64" in relocations
            and "stats_value" in relocations
        )

        report(
            "Compiler-generated external data relocation",
            "R_X86_64_64" in relocations
            and "stats_counter" in relocations
        )

        original_hashes = {
            path: digest(path)
            for path in objects + packages
        }

        outputs = []

        for root, provider in [(0, 1), (2, 1), (3, 4)]:

            output = work / f"root-{root}.ueec"

            result = run([
                linker,
                "--root", str(root),
                "-o", output,
                *packages
            ])

            rows = [
                line
                for line in result.splitlines()
                if line.startswith("consumer=")
            ]

            report(
                f"Five-package linking: root {root}",
                output.is_file()
                and "Packages:       5" in result
                and "Container construction: PASS" in result
                and "Symbol resolution: PASS" in result
            )

            report(
                f"Two expected symbol bindings: root {root}",
                "Bindings: 2" in result
                and len(rows) == 2
                and all(
                    row.startswith(f"consumer={root} ")
                    and f" provider={provider} " in row
                    for row in rows
                )
            )

            outputs.append(output)

        report(
            "All root selections preserve identical container bytes",
            all(
                path.read_bytes() == outputs[0].read_bytes()
                for path in outputs
            )
        )

        inspection = run([
            metadata_info,
            outputs[0]
        ])

        print("\n=== Linked compiler-generated metadata ===")
        print(inspection)

        report(
            "All package metadata validated",
            "Container metadata validation: PASS" in inspection
            and inspection.count("Metadata validation: PASS") == 5
        )

        report(
            "Data symbol export preserved",
            'EXPORT "stats_counter"' in inspection
        )

        report(
            "Data symbol import preserved",
            'IMPORT "stats_counter"' in inspection
        )

        report(
            "Function symbol export and import preserved",
            'EXPORT "stats_value"' in inspection
            and 'IMPORT "stats_value"' in inspection
        )

        missing = work / "missing.ueec"

        result = subprocess.run(
            [
                str(linker),
                "--root", "0",
                "-o", str(missing),
                str(packages[3]),
                str(packages[1])
            ],
            capture_output=True,
            text=True
        )

        report(
            "Missing compiler-generated library rejected",
            result.returncode != 0
            and "MISSING LIBRARY" in result.stderr
            and not missing.exists()
        )

        report(
            "All ELF objects and input UEEC packages unchanged",
            all(
                digest(path) == checksum
                for path, checksum in original_hashes.items()
            )
        )

        print("Linked file SHA-256:", digest(outputs[0]))
        print("Linked file size:", outputs[0].stat().st_size)
        print("Generated ELF objects:", len(objects))
        print("Generated UEEC packages:", len(packages))


try:
    main()

except (AssertionError, RuntimeError, OSError) as error:
    print(error)
    print(f"\nPassed: {passed}")
    print("Failed: 1")
    print("Stage 15 compiler pipeline: FAIL")
    raise SystemExit(1)

print(f"\nPassed: {passed}")
print("Failed: 0")
print(f"Total:  {passed}")
print("Stage 15 compiler pipeline: PASS")

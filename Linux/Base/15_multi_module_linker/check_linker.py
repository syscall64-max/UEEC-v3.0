from pathlib import Path
import hashlib
import os
import struct
import subprocess
import tempfile

base = Path(__file__).resolve().parent
stage11 = base.parent / "11_elf_to_ueec"
stage10 = base.parent / "10_container_format"

linker = base / "ueec_link"

counts = {
    "Positive controls": 0,
    "Negative controls": 0,
    "Truncated prefixes": 0,
    "File safety checks": 0
}


def report(category, name, ok, quiet=False):
    if not quiet or not ok:
        print(f"{name:58s} {'PASS' if ok else 'FAIL'}")

    if not ok:
        raise AssertionError(name)

    counts[category] += 1


def invoke(*arguments):
    return subprocess.run(
        [str(linker), *map(str, arguments)],
        capture_output=True,
        text=True,
        timeout=15
    )


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def parse(data):
    position = 0

    def take(size):
        nonlocal position

        if size < 0 or position + size > len(data):
            raise ValueError("Truncated container")

        result = data[position:position + size]
        position += size

        return result

    if take(4) != b"UEEC":
        raise ValueError("Invalid magic")

    version_byte = take(1)[0]
    format_id = take(1)[0]

    if version_byte & 0x7f != 1 or format_id > 2:
        raise ValueError("Unsupported header")

    endian = "big" if version_byte & 0x80 else "little"

    def integer(width):
        return int.from_bytes(take(width), endian)

    package_count = integer(2)
    name_count = integer(2)

    packages = [
        integer(6)
        for _ in range(package_count)
    ]

    local_counts = [
        (package >> 42) & 63
        for package in packages
    ]

    mapping_count = sum(local_counts)

    mappings = [
        (integer(2), integer(4))
        for _ in range(mapping_count)
    ]

    section_count = 1 + max(
        (section for _, section in mappings),
        default=0
    )

    width = 2 << format_id

    headers = [
        (integer(2), integer(width), integer(width))
        for _ in range(section_count)
    ]

    lengths = list(take(name_count))

    indexes = [
        integer(2)
        for _ in range(package_count)
    ]

    names = [
        take(length)
        for length in lengths
    ]

    metadata_size = position

    header_type, header_span, header_data = headers[0]

    if (
        header_type != 0
        or header_data != metadata_size
        or header_span < metadata_size
    ):
        raise ValueError("Invalid HEADER")

    take(header_span - metadata_size)

    sections = [None]

    for section_type, span, size in headers[1:]:

        if size > span:
            raise ValueError("Invalid section size")

        offset = position

        if section_type in (3, 10, 11):
            payload = b""
        else:
            payload = take(size)
            take(span - size)

        sections.append({
            "type": section_type,
            "size": size,
            "span": span,
            "payload": payload,
            "offset": offset
        })

    if position != len(data):
        raise ValueError("Trailing data")

    views = []

    for i, package in enumerate(packages):

        local = [
            section
            for owner, section in mappings
            if owner == i
        ]

        if len(local) != local_counts[i]:
            raise ValueError("Invalid mapping count")

        if any(
            section == 0 or section >= section_count
            for section in local
        ):
            raise ValueError("Invalid global section")

        views.append({
            "name": names[indexes[i]],
            "header": package,
            "sections": local
        })

    return {
        "format": format_id,
        "endian": endian,
        "metadata_size": metadata_size,
        "packages": views,
        "sections": sections,
        "mappings": mappings
    }


def signature(section):
    return (
        section["type"],
        section["size"],
        section["span"],
        section["payload"]
    )


def verify_output(output, inputs):
    combined = parse(output.read_bytes())

    if len(combined["packages"]) != len(inputs):
        return False

    expected_endian = parse(
        inputs[0].read_bytes()
    )["endian"]

    if combined["endian"] != expected_endian:
        return False

    next_global = 1

    for package_index, path in enumerate(inputs):

        source = parse(path.read_bytes())

        old = source["packages"][0]
        new = combined["packages"][package_index]

        if (
            old["name"] != new["name"]
            or old["header"] != new["header"]
            or len(old["sections"]) != len(new["sections"])
        ):
            return False

        if source["format"] > combined["format"]:
            return False

        for old_index, new_index in zip(
            old["sections"],
            new["sections"]
        ):

            if new_index != next_global:
                return False

            next_global += 1

            if signature(
                source["sections"][old_index]
            ) != signature(
                combined["sections"][new_index]
            ):
                return False

    return next_global == len(combined["sections"])


def synthetic(name, endian, format_id, machine=10):
    width = 2 << format_id
    order = "<" if endian == "little" else ">"

    header_size = 2 + 2 * width

    metadata_size = (
        10 + 6 + 6 + 2 * header_size
        + 1 + 2 + len(name)
    )

    package = (
        (1 << 2)
        | (1 << 3)
        | (machine << 15)
        | (2 << 27)
        | (2 << 31)
        | (1 << 42)
    )

    def integer(value, size):
        return value.to_bytes(size, endian)

    def section(section_type, span, size):
        return (
            integer(section_type, 2)
            + integer(span, width)
            + integer(size, width)
        )

    return b"".join([
        b"UEEC",
        bytes([
            1 | (0x80 if endian == "big" else 0),
            format_id
        ]),
        struct.pack(order + "HH", 1, 1),
        integer(package, 6),
        struct.pack(order + "HI", 0, 1),
        section(0, metadata_size, metadata_size),
        section(1, 8, 1),
        bytes([len(name)]),
        integer(0, 2),
        name,
        b"\x90" + bytes(7)
    ])


def main():
    names = [
        "exit",
        "app",
        "libmath",
        "mixed",
        "fixture_abs64_pair",
        "fixture_bss_abs64"
    ]

    fixtures = {
        name: stage11 / f"{name}.ueec"
        for name in names
    }

    original = {
        path: digest(path)
        for path in fixtures.values()
    }

    with tempfile.TemporaryDirectory(
        prefix="ueec-stage15-cli-"
    ) as directory:

        work = Path(directory)

        def positive(label, inputs, root=None):
            output = work / f"positive-{counts['Positive controls']}.ueec"

            options = (
                [] if root is None
                else ["--root", str(root)]
            )

            result = invoke(
                *options, "-o", output, *inputs
            )

            ok = (
                result.returncode == 0
                and output.is_file()
                and verify_output(output, inputs)
                and (
                    root is None
                    or "Symbol resolution: PASS" in result.stdout
                )
            )

            report("Positive controls", label, ok)

            return output

        def negative(
            label, inputs, root=None,
            expected=None, quiet=False,
            category="Negative controls"
        ):
            output = work / "rejected.ueec"

            options = (
                [] if root is None
                else ["--root", str(root)]
            )

            result = invoke(
                *options, "-o", output, *inputs
            )

            report(
                category,
                label,
                result.returncode != 0
                and not output.exists()
                and (
                    expected is None
                    or expected in result.stderr
                ),
                quiet
            )

        for name, path in fixtures.items():
            positive(f"Single package: {name}", [path])

        pair = [
            fixtures["app"],
            fixtures["libmath"]
        ]

        linked = positive(
            "Application and library", pair, root=0
        )

        structural = positive(
            "Structural linking", pair
        )

        report(
            "Positive controls",
            "Structural and resolved output identical",
            linked.read_bytes() == structural.read_bytes()
        )

        positive(
            "Reverse package order",
            list(reversed(pair)),
            root=1
        )

        positive(
            "Mixed relocation and imports",
            [fixtures["mixed"], fixtures["libmath"]],
            root=0
        )

        positive(
            "Memory-only section in multi-package output",
            [
                fixtures["fixture_bss_abs64"],
                fixtures["libmath"]
            ]
        )

        generated = {}

        for endian in ("little", "big"):

            for fmt in (0, 1, 2):

                path = work / f"{endian}-{fmt}.ueec"

                path.write_bytes(
                    synthetic(
                        f"{endian}{fmt}".encode(),
                        endian,
                        fmt
                    )
                )

                generated[endian, fmt] = path

                positive(
                    f"Independent {endian} {16 << fmt}-bit input",
                    [path]
                )

            output = positive(
                f"Mixed section widths: {endian}",
                [
                    generated[endian, 0],
                    generated[endian, 1],
                    generated[endian, 2]
                ]
            )

            report(
                "Positive controls",
                f"Widest format preserved: {endian}",
                parse(output.read_bytes())["format"] == 2
            )

        negative(
            "Duplicate package name",
            [fixtures["app"], fixtures["app"]],
            expected="DUPLICATE PACKAGE NAME"
        )

        negative(
            "Mixed metadata byte order",
            [
                generated["little", 0],
                generated["big", 0]
            ],
            expected="METADATA BYTE ORDER MISMATCH"
        )

        negative(
            "Missing library",
            [fixtures["app"]],
            root=0,
            expected="MISSING LIBRARY"
        )

        negative(
            "Library root rejected",
            pair, root=1,
            expected="INVALID ROOT PACKAGE"
        )

        negative(
            "Root index outside container",
            pair, root=2,
            expected="INVALID ROOT PACKAGE"
        )

        for root in (
            "-1", "+1", "65536",
            "0x1", "abc", "", " 0"
        ):

            negative(
                f"Invalid root argument: {root!r}",
                pair,
                root=root
            )

        negative(
            "Missing input file",
            [work / "absent.ueec"]
        )

        negative(
            "Directory input",
            [work]
        )

        fifo = work / "input.fifo"
        os.mkfifo(fifo)

        negative(
            "FIFO input rejected without waiting",
            [fifo]
        )

        negative(
            "Multi-package input unsupported",
            [stage10 / "roundtrip.16.le.ueec"],
            expected="UNSUPPORTED PACKAGE COUNT"
        )

        invalid = work / "invalid.ueec"

        source = fixtures["app"].read_bytes()

        for index, value, label in [
            (0, 0, "Invalid magic"),
            (4, 127, "Unsupported version"),
            (5, 255, "Unsupported format")
        ]:

            mutated = bytearray(source)
            mutated[index] = value

            invalid.write_bytes(mutated)

            negative(label, [invalid])

        invalid.write_bytes(source + b"\x00")

        negative("Trailing data rejected", [invalid])

        invalid.write_bytes(
            synthetic(b"other", "little", 0, machine=0)
        )

        negative(
            "Unsupported target rejected",
            [invalid],
            expected="UNSUPPORTED TARGET"
        )

        invalid.write_bytes(
            synthetic(b"a\x00b", "little", 0)
        )

        negative(
            "Embedded NUL name rejected",
            [invalid],
            expected="INVALID PACKAGE NAME"
        )

        view = parse(source)

        imports = next(
            section
            for section in view["sections"][1:]
            if section["type"] == 7
        )

        mutated = bytearray(source)
        mutated[imports["offset"]] = 255

        invalid.write_bytes(mutated)

        negative(
            "Invalid IMPORT metadata rejected",
            [invalid],
            expected="INVALID METADATA"
        )

        mutated = bytearray(source)

        start = imports["offset"]

        offset = imports["payload"].find(b"multiply")

        if offset < 0:
            raise AssertionError("Missing reference symbol")

        mutated[start + offset:start + offset + 8] = b"subtract"

        invalid.write_bytes(mutated)

        negative(
            "Missing named symbol rejected",
            [invalid, fixtures["libmath"]],
            root=0,
            expected="MISSING SYMBOL"
        )

        for name, path in fixtures.items():

            data = path.read_bytes()

            for length in range(len(data)):

                invalid.write_bytes(data[:length])

                negative(
                    f"{name}: truncated prefix {length}",
                    [invalid],
                    quiet=True,
                    category="Truncated prefixes"
                )

        existing = work / "existing.ueec"
        sentinel = b"EXISTING FILE MUST NOT CHANGE"

        existing.write_bytes(sentinel)

        result = invoke("-o", existing, *pair)

        report(
            "File safety checks",
            "Existing output cannot be overwritten",
            result.returncode != 0
            and existing.read_bytes() == sentinel
        )

        copied = work / "copied-input.ueec"
        copied.write_bytes(source)

        result = invoke("-o", copied, copied)

        report(
            "File safety checks",
            "Input and output path collision rejected",
            result.returncode != 0
            and copied.read_bytes() == source
        )

        symbolic = work / "symbolic.ueec"
        symbolic.symlink_to(existing)

        result = invoke("-o", symbolic, *pair)

        report(
            "File safety checks",
            "Existing symbolic link preserved",
            result.returncode != 0
            and symbolic.is_symlink()
            and existing.read_bytes() == sentinel
        )

        hard = work / "hard.ueec"
        os.link(existing, hard)

        result = invoke("-o", hard, *pair)

        report(
            "File safety checks",
            "Existing hard link preserved",
            result.returncode != 0
            and os.path.samefile(existing, hard)
            and existing.read_bytes() == sentinel
        )

        report(
            "File safety checks",
            "No abandoned temporary output files",
            not list(work.glob("*.tmp.*"))
        )

        report(
            "File safety checks",
            "All reference source files unchanged",
            all(
                digest(path) == checksum
                for path, checksum in original.items()
            )
        )


try:
    main()

except (
    AssertionError,
    ValueError,
    OSError,
    subprocess.TimeoutExpired
) as error:

    print(error)
    print(f"Passed: {sum(counts.values())}")
    print("Failed: 1")
    print("Stage 15 CLI regression: FAIL")

    raise SystemExit(1)

print()

for name, count in counts.items():
    print(f"{name + ':':24s} {count}")

print(f"Passed: {sum(counts.values())}")
print("Failed: 0")
print("Stage 15 CLI regression: PASS")

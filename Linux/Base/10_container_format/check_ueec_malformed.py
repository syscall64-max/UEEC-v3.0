from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

positive = 0
prefixes = 0
targeted = 0

inspector = Path("./ueec_info").resolve()

fixtures = [
    "fixture.le.ueec",
    "fixture.be.ueec",
]

fixtures += [
    f"roundtrip.{bits}.{endian}.ueec"
    for bits in (16, 32, 64)
    for endian in ("le", "be")
]


def check(path, data, valid, label):
    path.write_bytes(data)

    result = subprocess.run(
        [str(inspector), str(path)],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.PIPE,
        timeout=5,
        text=True
    )

    if any(marker in result.stderr for marker in (
        "AddressSanitizer",
        "LeakSanitizer",
        "UndefinedBehaviorSanitizer",
        "runtime error:",
    )):
        raise SystemExit(
            f"{label}: sanitizer failure\\n"
            f"{result.stderr}"
        )

    expected = 0 if valid else 1

    if result.returncode != expected:
        raise SystemExit(
            f"{label}: FAIL\n"
            f"Expected exit: {expected}\n"
            f"Actual exit: {result.returncode}\n"
            f"Stderr: {result.stderr}"
        )

    if not valid and not result.stderr.startswith("UEEC error:"):
        raise SystemExit(
            f"{label}: uncontrolled rejection\n"
            f"{result.stderr}"
        )


def mutations(data):
    endian = "big" if data[4] & 0x80 else "little"
    format_id = data[5]
    width = 2 << format_id
    shsize = 2 + 2 * width

    def read(offset, size):
        return int.from_bytes(
            data[offset:offset + size], endian
        )

    def replace(offset, size, value):
        result = bytearray(data)

        result[offset:offset + size] = value.to_bytes(
            size, endian
        )

        return result

    packages = read(6, 2)
    names = read(8, 2)

    package_words = [
        read(10 + i * 6, 6)
        for i in range(packages)
    ]

    mapping_count = sum(
        (word >> 42) & 0x3f
        for word in package_words
    )

    mapping_offset = 10 + packages * 6

    mappings = [
        (
            read(mapping_offset + i * 6, 2),
            read(mapping_offset + i * 6 + 2, 4)
        )
        for i in range(mapping_count)
    ]

    section_count = 1 + max(
        section for _, section in mappings
    )

    sh_offset = mapping_offset + mapping_count * 6

    names_offset = sh_offset + section_count * shsize

    name_indexes_offset = names_offset + names

    header_offset = sh_offset
    code_offset = sh_offset + shsize

    maximum = (1 << (width * 8)) - 1

    yield "Invalid magic", replace(0, 1, 0)

    yield "Version zero", replace(4, 1, data[4] & 0x80)

    yield "Unsupported version", replace(
        4, 1, (data[4] & 0x80) | 127
    )

    yield "Unsupported format 3", replace(5, 1, 3)

    yield "Unsupported format 255", replace(5, 1, 255)

    yield "Excessive package count", replace(6, 2, 65535)

    yield "Excessive name count", replace(8, 2, 65535)

    yield "Invalid mapping count", replace(
        10, 6,
        (package_words[0] & ~(0x3f << 42)) | (63 << 42)
    )

    yield "Invalid package index", replace(
        mapping_offset, 2, 65535
    )

    yield "Explicit HEADER mapping", replace(
        mapping_offset + 2, 4, 0
    )

    yield "Extreme section index", replace(
        mapping_offset + 2, 4, 0xffffffff
    )

    if packages == 1:

        yield "Missing global section index", replace(
            mapping_offset + 2, 4, 2
        )

    else:

        yield "Missing global section index", replace(
            mapping_offset + (mapping_count - 1) * 6 + 2,
            4, mapping_count
        )

    yield "Zero name length", replace(
        names_offset, 1, 0
    )

    yield "Truncated name bytes", replace(
        names_offset, 1, 255
    )

    yield "Invalid name index", replace(
        name_indexes_offset, 2, 65535
    )

    yield "Missing HEADER", replace(
        header_offset, 2, 1
    )

    yield "Incorrect HEADER data size", replace(
        header_offset + 2 + width, width, 0
    )

    yield "Incorrect HEADER section size", replace(
        header_offset + 2, width, 0
    )

    yield "Duplicate HEADER", replace(
        code_offset, 2, 0
    )

    yield "Unknown section type", replace(
        code_offset, 2, 65535
    )

    yield "Invalid section size relationship", replace(
        code_offset + 2 + width, width, maximum
    )

    yield "Empty entry CODE", replace(
        code_offset + 2 + width, width, 0
    )

    first_package = mappings[0][0]

    second = next(
        i for i in range(1, mapping_count)
        if mappings[i][0] == first_package
    )

    result = bytearray(data)

    first_offset = mapping_offset
    second_offset = mapping_offset + second * 6

    result[first_offset:first_offset + 6] = (
        data[second_offset:second_offset + 6]
    )

    result[second_offset:second_offset + 6] = (
        data[first_offset:first_offset + 6]
    )

    yield "Invalid program entry mapping", result

    bss_index = next(
        i for i in range(section_count)
        if read(sh_offset + i * shsize, 2) == 3
    )

    yield "Missing file-backed payload", replace(
        sh_offset + bss_index * shsize, 2, 2
    )

    yield "Unexpected trailing byte", data + b"\0"


with TemporaryDirectory(
    prefix="ueec-stage10-malformed-"
) as temporary:

    path = Path(temporary) / "candidate.ueec"

    for filename in fixtures:

        data = Path(filename).read_bytes()

        check(path, data, True, filename)
        positive += 1

        for length in range(len(data)):

            check(
                path,
                data[:length],
                False,
                f"{filename}: prefix {length}"
            )

            prefixes += 1

        local = 0

        for label, invalid in mutations(data):

            check(
                path, invalid, False,
                f"{filename}: {label}"
            )

            targeted += 1
            local += 1

        # Positive control: padding is not required to be zero.

        padding_offset = {
            "fixture.le.ueec": 53,
            "fixture.be.ueec": 53,
            "roundtrip.16.le.ueec": 121,
            "roundtrip.16.be.ueec": 121,
            "roundtrip.32.le.ueec": 149,
            "roundtrip.32.be.ueec": 149,
            "roundtrip.64.le.ueec": 205,
            "roundtrip.64.be.ueec": 205,
        }[filename]

        padded = bytearray(data)
        padded[padding_offset] = 0x55

        check(
            path, padded, True,
            f"{filename}: nonzero padding"
        )

        positive += 1

        print(
            f"{filename}: PASS "
            f"({len(data)} truncated prefixes, "
            f"{local} targeted mutations)"
        )

print()
print(f"Positive controls:  {positive}")
print(f"Truncated prefixes: {prefixes}")
print(f"Targeted mutations: {targeted}")
print(f"Passed: {positive + prefixes + targeted}")
print("Failed: 0")
print("Malformed container validation: PASS")

from pathlib import Path
from tempfile import TemporaryDirectory
import struct
import subprocess

resolver = Path("./ueec_resolve_info").resolve()

source = Path("../11_elf_to_ueec").resolve()

app = source / "app.ueec"
math = source / "libmath.ueec"
mixed = source / "mixed.ueec"
exit_program = source / "exit.ueec"

multi = Path(
    "../10_container_format/roundtrip.16.le.ueec"
).resolve()

positive = 0
negative = 0
prefixes = 0


def binding(consumer, section, offset, provider, symbol):
    return (
        f"consumer={consumer} "
        f"destination={section}:{offset} "
        f"global={section} "
        f"provider={provider} "
        f"symbol=1:{symbol} global=1 type=1"
    )


def check(label, args, expected, order=None,
          bindings=None, category="negative",
          error=None, quiet=False):

    global positive, negative, prefixes

    result = subprocess.run(
        [str(resolver), *map(str, args)],
        capture_output=True,
        text=True,
        timeout=5
    )

    if result.returncode != expected:
        raise SystemExit(
            f"{label}: FAIL\n"
            f"Expected exit status: {expected}\n"
            f"Actual exit status: {result.returncode}\n"
            f"STDOUT:\n{result.stdout}\n"
            f"STDERR:\n{result.stderr}"
        )

    if expected == 0:

        lines = result.stdout.splitlines()

        actual = [
            line for line in lines
            if line.startswith("consumer=")
        ]

        wanted_order = "Dependency order:"

        if order:
            wanted_order += " " + " ".join(map(str, order))

        assert not result.stderr, label
        assert actual == bindings, label
        assert wanted_order in lines, label
        assert f"Bindings: {len(bindings)}" in lines, label
        assert "Symbol resolution: PASS" in lines, label

    else:

        assert not result.stdout, label

        if expected == 1:
            assert result.stderr.startswith(
                "UEEC resolver error:"
            ), label

        if expected == 2:
            assert result.stderr.startswith("Usage:"), label

        if error:
            assert error in result.stderr, label

    if category == "positive":
        positive += 1
    elif category == "prefix":
        prefixes += 1
    else:
        negative += 1

    if not quiet:
        print(f"{label:48} PASS")


def sections(data):

    assert data[:6] == b"UEEC\x01\x00"

    packages, names = struct.unpack_from("<HH", data, 6)

    assert packages == 1
    assert names == 1

    word = int.from_bytes(data[10:16], "little")

    mappings = (word >> 42) & 63

    offset = 16 + mappings * 6

    cursor = 0
    result = {}

    for i in range(mappings + 1):

        kind, size, used = struct.unpack_from(
            "<HHH", data, offset + i * 6
        )

        assert used <= size

        if kind not in (3, 10, 11):

            result[kind] = (
                cursor,
                data[cursor:cursor + used]
            )

            cursor += size

    assert cursor == len(data)

    return result


def build_container(name, parts, library):

    package = (
        (1 << 2) |
        (1 << (4 if library else 3)) |
        (10 << 15) |
        (2 << 27) |
        (2 << 31) |
        (len(parts) << 42)
    )

    metadata = (
        10 + 6 + 6 * len(parts)
        + 6 * (len(parts) + 1)
        + 1 + 2 + len(name)
    )

    return (
        b"UEEC"
        + bytes([1, 0])
        + struct.pack("<HH", 1, 1)
        + package.to_bytes(6, "little")
        + b"".join(
            struct.pack("<HI", 0, i)
            for i in range(1, len(parts) + 1)
        )
        + struct.pack("<HHH", 0, metadata, metadata)
        + b"".join(
            struct.pack("<HHH", kind, len(data), len(data))
            for kind, data in parts
        )
        + bytes([len(name)])
        + struct.pack("<H", 0)
        + name
        + b"".join(data for _, data in parts)
    )


app_data = app.read_bytes()
math_data = math.read_bytes()

app_parts = sections(app_data)
math_parts = sections(math_data)


def bridge(dependency):

    imports = bytearray(app_parts[7][1])

    assert imports[6:12] == b"\x04\x00math"

    imports[8:12] = dependency

    return build_container(
        b"node",
        [
            (1, math_parts[1][1]),
            (2, app_parts[2][1]),
            (6, math_parts[6][1]),
            (7, imports)
        ],
        True
    )


with TemporaryDirectory(
    prefix="ueec-stage13-resolver-"
) as temporary:

    root = Path(temporary)

    candidate = root / "candidate.ueec"
    intermediary = root / "bridge.ueec"
    cyclic = root / "cycle.ueec"

    intermediary.write_bytes(bridge(b"leaf"))
    cyclic.write_bytes(bridge(b"math"))

    app_bindings = [
        binding(0, 2, 0, 1, 0),
        binding(0, 2, 8, 1, 16)
    ]

    check(
        "Application binding table",
        [app, "math", math], 0,
        [1], app_bindings, "positive"
    )

    check(
        "Mixed binding table",
        [mixed, "math", math], 0,
        [1], [
            binding(0, 3, 8, 1, 0),
            binding(0, 3, 16, 1, 16)
        ], "positive"
    )

    check(
        "Program without imports",
        [exit_program], 0,
        [], [], "positive"
    )

    check(
        "Unused library alias",
        [app, "math", math, "unused", math],
        0, [1], app_bindings, "positive"
    )

    check(
        "Provider registered under identifier two",
        [app, "unused", math, "math", math],
        0, [2], [
            binding(0, 2, 0, 2, 0),
            binding(0, 2, 8, 2, 16)
        ], "positive"
    )

    check(
        "Transitive binding table",
        [app, "math", intermediary, "leaf", math],
        0, [2, 1], [
            binding(1, 2, 0, 2, 0),
            binding(1, 2, 8, 2, 16),
            *app_bindings
        ], "positive"
    )

    check(
        "Transitive binding with reverse registry order",
        [app, "leaf", math, "math", intermediary],
        0, [1, 2], [
            binding(2, 2, 0, 1, 0),
            binding(2, 2, 8, 1, 16),
            binding(0, 2, 0, 2, 0),
            binding(0, 2, 8, 2, 16)
        ], "positive"
    )

    check(
        "Missing direct dependency",
        [app], 1, error="Missing library"
    )

    check(
        "Incorrect library alias",
        [app, "wrong", math],
        1, error="Missing library"
    )

    check(
        "Duplicate registry name",
        [app, "math", math, "math", math], 1
    )

    check(
        "Empty registry name",
        [app, "", math], 1
    )

    check(
        "Program registered as library",
        [app, "math", exit_program], 1
    )

    check(
        "Multi-package root rejected by CLI",
        [multi], 1
    )

    check(
        "Multi-package provider rejected by CLI",
        [app, "math", multi], 1
    )

    check(
        "Missing root file",
        [root / "missing.ueec"], 1
    )

    check(
        "Missing library file",
        [app, "math", root / "missing.ueec"], 1
    )

    check(
        "Missing transitive dependency",
        [app, "math", intermediary],
        1, error="Missing library"
    )

    check(
        "Self dependency",
        [app, "math", cyclic],
        1, error="Dependency cycle"
    )

    check(
        "Two-library dependency cycle",
        [app, "math", intermediary, "leaf", cyclic],
        1, error="Dependency cycle"
    )

    assert app_data.count(b"multiply") == 1

    candidate.write_bytes(
        app_data.replace(b"multiply", b"subtract", 1)
    )

    check(
        "Missing symbol prevents partial output",
        [candidate, "math", math],
        1, error="Missing symbol"
    )

    ordinal_import = (
        struct.pack("<HHH", 0, 0, 1)
        + struct.pack("<H", 4)
        + b"math"
        + struct.pack("<H", 1)
        + struct.pack("<BHHH", 1, 1, 0, 7)
    )

    candidate.write_bytes(
        build_container(
            b"ordinal",
            [
                (1, app_parts[1][1]),
                (2, app_parts[2][1]),
                (7, ordinal_import)
            ],
            False
        )
    )

    check(
        "Unsupported ordinal resolution",
        [candidate, "math", math],
        1, error="Unsupported ordinal"
    )

    candidate.write_bytes(b"\0" + app_data[1:])

    check(
        "Invalid root magic",
        [candidate, "math", math], 1
    )

    candidate.write_bytes(b"\0" + math_data[1:])

    check(
        "Invalid provider magic",
        [app, "math", candidate], 1
    )

    candidate.write_bytes(app_data + b"\0")

    check(
        "Unexpected root trailing byte",
        [candidate, "math", math], 1
    )

    invalid = bytearray(app_data)

    import_offset = app_parts[7][0]

    struct.pack_into(
        "<H", invalid, import_offset + 17, 1
    )

    candidate.write_bytes(invalid)

    check(
        "Misaligned import slot",
        [candidate, "math", math], 1
    )

    check("No arguments", [], 2)

    check(
        "Incomplete library argument pair",
        [app, "math"], 2
    )

    for length in range(len(app_data)):

        candidate.write_bytes(app_data[:length])

        check(
            f"Root prefix {length}",
            [candidate, "math", math],
            1, category="prefix", quiet=True
        )

    print(
        f"Root truncated prefixes: {len(app_data)} PASS"
    )

    for length in range(len(math_data)):

        candidate.write_bytes(math_data[:length])

        check(
            f"Provider prefix {length}",
            [app, "math", candidate],
            1, category="prefix", quiet=True
        )

    print(
        f"Provider truncated prefixes: {len(math_data)} PASS"
    )

assert app.read_bytes() == app_data
assert math.read_bytes() == math_data

print()
print(f"Positive controls:  {positive}")
print(f"Negative controls:  {negative}")
print(f"Truncated prefixes: {prefixes}")
print(f"Passed: {positive + negative + prefixes}")
print("Failed: 0")
print("Stage 13 CLI regression: PASS")

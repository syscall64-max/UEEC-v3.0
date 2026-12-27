from pathlib import Path
import hashlib

checks = 0


def verify(condition, message):
    global checks

    if not condition:
        raise SystemExit(f"FAIL: {message}")

    checks += 1


def check_fixture(path, format_id, endian, multi):
    data = Path(path).read_bytes()
    width = 2 << format_id

    if multi:
        package_words = [
            0x0c | (4 << 42),
            0x0c | (3 << 42),
        ]

        mappings = [
            (0, 1), (1, 1),
            (0, 2), (1, 6),
            (0, 3), (1, 5),
            (0, 4),
        ]

        names = [b"alpha", b"beta"]
        indexes = [0, 1]

        metadata_size = {
            0: 121,
            1: 149,
            2: 205,
        }[format_id]

        sections = [
            (0, 224, metadata_size),
            (1, 16, 5),
            (2, 8, 3),
            (3, 1024, 1000),
            (10, 4096, 4096),
            (11, 2048, 2048),
            (4, 8, 4),
        ]

        payloads = {
            1: bytes([1, 2, 3, 4, 5]),
            2: bytes([0xa1, 0xa2, 0xa3]),
            6: bytes([0xb1, 0xb2, 0xb3, 0xb4]),
        }

        file_size = 256

    else:
        package_words = [
            0x0c | (2 << 42)
        ]

        mappings = [(0, 1), (0, 2)]

        names = [b"demo"]
        indexes = [0]

        metadata_size = 53

        sections = [
            (0, 64, metadata_size),
            (1, 8, 3),
            (3, 1024, 1000),
        ]

        payloads = {
            1: bytes([0x11, 0x22, 0x33])
        }

        file_size = 72

    cursor = 0

    def take(length):
        nonlocal cursor

        if length < 0 or cursor + length > len(data):
            raise SystemExit(f"{path}: truncated input")

        result = data[cursor:cursor + length]

        cursor += length

        return result

    def read_int(length):
        return int.from_bytes(take(length), endian)

    def pack_int(value, length):
        return value.to_bytes(length, endian)

    def pack_many(values):
        return b"".join(
            pack_int(value, length)
            for value, length in values
        )

    verify(len(data) == file_size,
           f"{path}: file size")

    verify(take(4) == b"UEEC",
           f"{path}: magic")

    control = read_int(1)

    verify((control & 0x7f) == 1,
           f"{path}: version")

    verify((control >> 7) == int(endian == "big"),
           f"{path}: byte order")

    verify(read_int(1) == format_id,
           f"{path}: format")

    package_count = read_int(2)
    name_count = read_int(2)

    verify(package_count == len(package_words),
           f"{path}: package count")

    verify(name_count == len(names),
           f"{path}: name count")

    actual_words = [
        read_int(6)
        for _ in range(package_count)
    ]

    verify(actual_words == package_words,
           f"{path}: package headers")

    mapping_count = sum(
        (word >> 42) & 0x3f
        for word in actual_words
    )

    verify(mapping_count == len(mappings),
           f"{path}: mapping count")

    actual_mappings = [
        (read_int(2), read_int(4))
        for _ in range(mapping_count)
    ]

    verify(actual_mappings == mappings,
           f"{path}: package mappings")

    global_count = 1 + max(
        (section for _, section in actual_mappings),
        default=0,
    )

    verify(global_count == len(sections),
           f"{path}: global section count")

    verify(
        set(section for _, section in actual_mappings)
        == set(range(1, global_count)),
        f"{path}: contiguous global indexes"
    )

    actual_sections = [
        (read_int(2), read_int(width), read_int(width))
        for _ in range(global_count)
    ]

    verify(actual_sections == sections,
           f"{path}: section headers")

    actual_lengths = [
        read_int(1)
        for _ in range(name_count)
    ]

    verify(actual_lengths == [len(name) for name in names],
           f"{path}: name lengths")

    actual_indexes = [
        read_int(2)
        for _ in range(package_count)
    ]

    verify(actual_indexes == indexes,
           f"{path}: name indexes")

    actual_names = [
        take(length)
        for length in actual_lengths
    ]

    verify(actual_names == names,
           f"{path}: name bytes")

    verify(cursor == metadata_size,
           f"{path}: metadata size")

    # Verify physical section storage independently.

    physical = 0

    for index, (type_id, span, logical) in enumerate(
        actual_sections
    ):
        verify(logical <= span,
               f"{path}: section {index} size relation")

        if type_id in (3, 10, 11):
            verify(index not in payloads,
                   f"{path}: memory-only section {index}")
            continue

        if index != 0:
            verify(
                data[physical:physical + logical]
                == payloads[index],
                f"{path}: section {index} payload"
            )

        verify(
            data[physical + logical:physical + span]
            == bytes(span - logical),
            f"{path}: section {index} padding"
        )

        physical += span

    verify(physical == len(data),
           f"{path}: physical file span")

    # Independently construct the expected binary.

    expected = bytearray(b"UEEC")

    expected += bytes([
        1 | (0x80 if endian == "big" else 0),
        format_id,
    ])

    expected += pack_many([
        (len(package_words), 2),
        (len(names), 2),
    ])

    for word in package_words:
        expected += pack_int(word, 6)

    for package, section in mappings:
        expected += pack_many([
            (package, 2),
            (section, 4),
        ])

    for type_id, section_size, data_size in sections:
        expected += pack_many([
            (type_id, 2),
            (section_size, width),
            (data_size, width),
        ])

    expected += bytes(len(name) for name in names)

    for index in indexes:
        expected += pack_int(index, 2)

    expected += b"".join(names)

    verify(len(expected) == metadata_size,
           f"{path}: independent metadata reconstruction")

    expected += bytes(sections[0][1] - metadata_size)

    for index, (type_id, span, logical) in enumerate(
        sections[1:], start=1
    ):
        if type_id in (3, 10, 11):
            continue

        expected += payloads[index]
        expected += bytes(span - logical)

    verify(bytes(expected) == data,
           f"{path}: independently reconstructed binary")

    print(f"{path}: PASS")
    print(f"  SHA-256: {hashlib.sha256(data).hexdigest()}")


for suffix, endian in (
    ("le", "little"),
    ("be", "big"),
):
    check_fixture(
        f"fixture.{suffix}.ueec",
        0, endian, False
    )

for format_id, bits in enumerate((16, 32, 64)):
    for suffix, endian in (
        ("le", "little"),
        ("be", "big"),
    ):
        check_fixture(
            f"roundtrip.{bits}.{suffix}.ueec",
            format_id, endian, True
        )

print()
print("Containers: 8")
print(f"Independent comparisons: {checks}")
print("Independent binary validation: PASS")

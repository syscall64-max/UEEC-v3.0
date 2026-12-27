from pathlib import Path
from tempfile import TemporaryDirectory
import struct
import subprocess

ARCHITECTURES = (
    "x86_64",
    "i386",
    "x32",
    "aarch64",
    "aarch64_be",
    "armv7",
    "rv64",
    "rv32",
)

PASS_MARKER = "Integrated ELF inspection: PASS"

passed = 0
failed = 0
negative_tests = 0
positive_tests = 0


def run_case(path, name, data, diagnostic=None, valid=False):
    global passed, failed
    global negative_tests, positive_tests

    path.write_bytes(data)

    if valid:
        positive_tests += 1
    else:
        negative_tests += 1

    try:
        result = subprocess.run(
            ["./elf_inspect", str(path)],
            capture_output=True,
            text=True,
            errors="replace",
            timeout=5
        )

        if valid:
            ok = (
                result.returncode == 0
                and PASS_MARKER in result.stdout
            )
        else:
            ok = (
                result.returncode == 1
                and PASS_MARKER not in result.stdout
            )

            if diagnostic is not None:
                ok = (
                    ok and diagnostic.lower()
                    in result.stderr.lower()
                )

        if ok:
            passed += 1
        else:
            failed += 1

            print(f"  {name}: FAIL")
            print(f"    Exit code: {result.returncode}")
            print(f"    Expected:  {diagnostic}")
            print(f"    stderr:    {result.stderr.strip()}")

    except subprocess.TimeoutExpired:
        failed += 1
        print(f"  {name}: FAIL (timeout)")


def test_architecture(arch, temporary_path):
    path = Path(
        f"../07_multi_architecture/reloc.{arch}.o"
    )

    original = path.read_bytes()

    elf64 = original[4] == 2

    little = original[5] == 1

    byteorder = "little" if little else "big"
    endian = "<" if little else ">"

    width = 8 if elf64 else 4

    header_size = 64 if elf64 else 52

    header_format = endian + (
        "16sHHIQQQIHHHHHH"
        if elf64 else
        "16sHHIIIIIHHHHHH"
    )

    section_format = endian + (
        "IIQQQQIIQQ"
        if elf64 else
        "IIIIIIIIII"
    )

    header = struct.unpack_from(
        header_format, original
    )

    shoff = header[6]
    shentsize = header[11]
    shnum = header[12]
    shstrndx = header[13]

    sections = [
        struct.unpack_from(
            section_format,
            original,
            shoff + index * shentsize
        )
        for index in range(shnum)
    ]

    maximum = (1 << (width * 8)) - 1

    sym_index = next(
        i for i, section in enumerate(sections)
        if section[1] == 2
    )

    rel_index = next(
        i for i, section in enumerate(sections)
        if section[1] in (4, 9)
    )

    symtab = sections[sym_index]
    reltab = sections[rel_index]

    str_index = symtab[6]

    strtab = sections[str_index]
    shstrtab = sections[shstrndx]

    target_index = reltab[7]

    sym_count = symtab[5] // symtab[9]

    section_fields = {
        "name":    (0, 4),
        "type":    (4, 4),
        "flags":   (8, width),
        "offset":  (24 if elf64 else 16, width),
        "size":    (32 if elf64 else 20, width),
        "link":    (40 if elf64 else 24, 4),
        "info":    (44 if elf64 else 28, 4),
        "entsize": (56 if elf64 else 36, width),
    }

    cases = []

    def add(name, data, diagnostic=None):
        cases.append((name, data, diagnostic))

    def patch(offset, field_width, value):
        data = bytearray(original)

        data[offset:offset + field_width] = (
            value.to_bytes(
                field_width,
                byteorder=byteorder
            )
        )

        return bytes(data)

    def section_patch(index, field, value):
        offset, field_width = section_fields[field]

        return patch(
            shoff + index * shentsize + offset,
            field_width,
            value
        )

    def bad_header(name, offset, field_width, value):
        add(
            name,
            patch(offset, field_width, value),
            "ELF header"
        )

    def bad_section_table(
        name, offset, field_width, value
    ):
        add(
            name,
            patch(offset, field_width, value),
            "Section table"
        )

    def bad_section(
        name, index, field, value, diagnostic
    ):
        add(
            name,
            section_patch(index, field, value),
            diagnostic
        )

    # Identification and ELF header.

    add("Empty file", b"")
    add("Truncated identification", original[:15], "ELF header")
    add("Truncated ELF header", original[:header_size - 1], "ELF header")

    bad_header("Invalid magic", 0, 1, 0)
    bad_header("Invalid class", 4, 1, 0)
    bad_header("Invalid encoding", 5, 1, 0)
    bad_header("Invalid identification version", 6, 1, 0)
    bad_header("Invalid ELF version", 20, 4, 0)

    bad_header(
        "Invalid ELF header size",
        52 if elf64 else 40,
        2, header_size - 1
    )

    # Section header table.

    shoff_field = 40 if elf64 else 32
    shentsize_field = 58 if elf64 else 46
    shnum_field = 60 if elf64 else 48
    shstrndx_field = 62 if elf64 else 50

    bad_section_table(
        "Section table overlaps header",
        shoff_field, width, header_size - 1
    )

    bad_section_table(
        "Section table beyond EOF",
        shoff_field, width, len(original) + 1
    )

    bad_section_table(
        "Maximum section table offset",
        shoff_field, width, maximum
    )

    bad_section_table(
        "Incorrect section entry size",
        shentsize_field, 2, shentsize - 1
    )

    bad_section_table(
        "Unsupported extended section count",
        shnum_field, 2, 0
    )

    bad_section_table(
        "Reserved section count",
        shnum_field, 2, 0xFF00
    )

    bad_section_table(
        "Invalid section name table index",
        shstrndx_field, 2, shnum
    )

    bad_section_table(
        "Unsupported extended name index",
        shstrndx_field, 2, 0xFFFF
    )

    add(
        "Truncated section header table",
        original[:shoff + shnum * shentsize - 1],
        "Section table"
    )

    # Section names and string table.

    bad_section(
        "Incorrect section name table type",
        shstrndx, "type", 1,
        "Invalid ELF string table"
    )

    bad_section(
        "Section name table beyond EOF",
        shstrndx, "offset", maximum,
        "Invalid ELF string table"
    )

    bad_section(
        "Empty section name table",
        shstrndx, "size", 0,
        "Invalid ELF string offset"
    )

    add(
        "Missing initial name table NUL",
        patch(shstrtab[4], 1, 0x41),
        "Invalid ELF string table"
    )

    add(
        "Missing final name table NUL",
        patch(shstrtab[4] + shstrtab[5] - 1, 1, 0x41),
        "Invalid ELF string table"
    )

    bad_section(
        "Invalid section name offset",
        target_index, "name", shstrtab[5],
        "Invalid ELF string offset"
    )

    # Section payload bounds.

    bad_section(
        "Target payload beyond EOF",
        target_index, "offset", maximum,
        "Invalid ELF section payload"
    )

    bad_section(
        "Maximum target payload size",
        target_index, "size", maximum,
        "Invalid ELF section payload"
    )

    bad_section(
        "Compressed target payload",
        target_index, "flags",
        sections[target_index][2] | 0x800,
        "Compressed ELF section is unsupported"
    )

    # Symbol table metadata.

    bad_section(
        "Incorrect symbol entry size",
        sym_index, "entsize", symtab[9] - 1,
        "Invalid ELF symbol table"
    )

    bad_section(
        "Nonintegral symbol table",
        sym_index, "size", symtab[5] - 1,
        "Invalid ELF symbol table"
    )

    bad_section(
        "Missing symbol string table",
        sym_index, "link", 0,
        "Invalid ELF symbol table"
    )

    bad_section(
        "Symbol string index beyond count",
        sym_index, "link", shnum,
        "Invalid ELF symbol table"
    )

    bad_section(
        "Invalid first nonlocal index zero",
        sym_index, "info", 0,
        "Invalid ELF symbol table"
    )

    bad_section(
        "First nonlocal beyond count",
        sym_index, "info", sym_count + 1,
        "Invalid ELF symbol table"
    )

    bad_section(
        "Incorrect symbol string table type",
        str_index, "type", 1,
        "Invalid ELF string table"
    )

    add(
        "Malformed symbol string table",
        patch(strtab[4] + strtab[5] - 1, 1, 0x41),
        "Invalid ELF string table"
    )

    bad_section(
        "Compressed symbol table",
        sym_index, "flags",
        symtab[2] | 0x800,
        "Compressed ELF section is unsupported"
    )

    bad_section(
        "Symbol table beyond EOF",
        sym_index, "offset", maximum,
        "Invalid ELF section payload"
    )

    # Individual symbol records.

    symbol_offset = symtab[4] + symtab[9]

    add(
        "Invalid symbol name offset",
        patch(symbol_offset, 4, strtab[5]),
        "Invalid ELF string offset"
    )

    symbol_section_field = (
        symbol_offset + (6 if elf64 else 14)
    )

    add(
        "Invalid symbol section index",
        patch(symbol_section_field, 2, shnum),
        "Invalid ELF symbol section index"
    )

    add(
        "Unsupported extended symbol index",
        patch(symbol_section_field, 2, 0xFFFF),
        "extended"
    )

    # Relocation table metadata.

    bad_section(
        "Incorrect relocation entry size",
        rel_index, "entsize", reltab[9] - 1,
        "Invalid ELF relocation table"
    )

    bad_section(
        "Nonintegral relocation count",
        rel_index, "size", reltab[5] - 1,
        "Invalid ELF relocation table"
    )

    bad_section(
        "Missing relocation symbol table",
        rel_index, "link", 0,
        "Invalid ELF relocation table"
    )

    bad_section(
        "Relocation symbol table beyond count",
        rel_index, "link", shnum,
        "Invalid ELF relocation table"
    )

    bad_section(
        "Missing relocation target",
        rel_index, "info", 0,
        "Invalid relocation target section"
    )

    bad_section(
        "Relocation target beyond count",
        rel_index, "info", shnum,
        "Invalid relocation target section"
    )

    bad_section(
        "Compressed relocation section",
        rel_index, "flags", reltab[2] | 0x800,
        "Compressed ELF section is unsupported"
    )

    bad_section(
        "Relocation table beyond EOF",
        rel_index, "offset", maximum,
        "Invalid ELF section payload"
    )

    # Individual relocation records.

    info_offset = reltab[4] + width

    info = int.from_bytes(
        original[info_offset:info_offset + width],
        byteorder
    )

    shift = 32 if elf64 else 8

    type_mask = (1 << shift) - 1

    invalid_info = (
        (sym_count << shift) | (info & type_mask)
    )

    add(
        "Invalid relocation symbol index",
        patch(info_offset, width, invalid_info),
        "Invalid relocation symbol index"
    )

    # Run positive control and malformed cases.

    previous_passed = passed
    previous_failed = failed

    run_case(
        temporary_path,
        "Unmodified reference",
        original,
        valid=True
    )

    for name, data, diagnostic in cases:
        run_case(
            temporary_path,
            name,
            data,
            diagnostic
        )

    print(
        f"{arch:<15} "
        f"PASS: {passed - previous_passed:<3} "
        f"FAIL: {failed - previous_failed:<3} "
        f"Negative cases: {len(cases)}"
    )


with TemporaryDirectory(
    prefix="ueec-stage08-malformed-"
) as directory:
    temporary_path = Path(directory) / "test.elf"

    for arch in ARCHITECTURES:
        test_architecture(arch, temporary_path)

print()
print(f"Positive controls: {positive_tests}")
print(f"Negative tests:    {negative_tests}")
print(f"Passed:            {passed}")
print(f"Failed:            {failed}")
print(f"Total:             {passed + failed}")

ok = (
    failed == 0
    and positive_tests == 8
    and negative_tests == 392
)

print()
print(
    "Malformed ELF validation:",
    "PASS" if ok else "FAIL"
)

raise SystemExit(0 if ok else 1)

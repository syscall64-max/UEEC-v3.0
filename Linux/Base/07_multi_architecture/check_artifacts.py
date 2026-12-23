from pathlib import Path

passed = 0


def report(name, condition):
    global passed

    if not condition:
        raise SystemExit(f"{name}: FAIL")

    passed += 1
    print(f"{name}: PASS")


def read(name):
    return Path(name).read_bytes()


def compare(name, first, second):
    report(name, read(first) == read(second))


report(
    "ELF object count",
    len(list(Path(".").glob("*.o"))) == 38
)

report(
    "Raw binary count",
    len(list(Path(".").glob("*.bin"))) == 62
)

compare(
    "ADD x86-64 / x32",
    "add.x86_64.text.bin",
    "add.x32.text.bin"
)

compare(
    "SYSCALL AArch64 LE / BE",
    "syscall.aarch64.text.bin",
    "syscall.aarch64_be.text.bin"
)

compare(
    "SYSCALL RV32 / RV64",
    "syscall.rv32.text.bin",
    "syscall.rv64.text.bin"
)

compare(
    "RELOC AArch64 LE / BE",
    "reloc.aarch64.text.bin",
    "reloc.aarch64_be.text.bin"
)

compare(
    "LAYOUT AArch64 LE / BE",
    "storage.aarch64.layout.bin",
    "storage.aarch64_be.layout.bin"
)

for arch in (
    "i386", "x32", "aarch64", "aarch64_be",
    "armv7", "rv64", "rv32"
):
    compare(
        f"RODATA {arch}",
        "storage.x86_64.rodata.bin",
        f"storage.{arch}.rodata.bin"
    )

native = read("syscall.x86_64.text.bin")
x32 = read("syscall.x32.text.bin")

differences = [
    i for i, (a, b) in enumerate(zip(native, x32))
    if a != b
]

report(
    "x86-64 / x32 syscall difference",
    len(native) == len(x32) == 9
    and differences == [4]
    and native[4] == 0
    and x32[4] == 0x40
)

le = read("storage.aarch64.data.bin")
be = read("storage.aarch64_be.data.bin")

report(
    "AArch64 data byte order",
    len(le) == len(be) == 32
    and le != be
    and all(
        le[offset:offset + width]
        == be[offset:offset + width][::-1]
        for offset, width in (
            (4, 4), (8, 8), (24, 8)
        )
    )
)

print()
print(f"Passed: {passed}")
print("Failed: 0")
print(f"Total:  {passed}")

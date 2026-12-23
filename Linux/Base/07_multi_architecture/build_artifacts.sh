#!/bin/sh

set -eu

build_target()
{
    arch=$1
    compiler=$2
    objcopy_tool=$3

    shift 3

    case "$arch" in
        rv32|rv64)
            rosection=.srodata
            ptrsection=.sdata
            ;;
        *)
            rosection=.rodata
            ptrsection=.data
            ;;
    esac

    for probe in add abi storage reloc syscall
    do
        case "$probe" in
            add)
                source=add.c
                standard=
                ;;
            syscall)
                source=syscall_probe.c
                standard=-std=gnu11
                ;;
            *)
                source="${probe}_probe.c"
                standard=-std=c11
                ;;
        esac

        if [ "$arch" = aarch64_be ]; then
            case "$probe" in
                add|abi)
                    continue
                    ;;
            esac
        fi

        "$compiler" $standard -O2 \
            -ffreestanding \
            -fno-pie \
            -fno-stack-protector \
            -fno-asynchronous-unwind-tables \
            -fno-unwind-tables \
            "$@" \
            -c "$source" \
            -o "$probe.$arch.o"
    done

    if [ "$arch" != aarch64_be ]; then
        "$objcopy_tool" -O binary -j .text \
            "add.$arch.o" \
            "add.$arch.text.bin"

        "$objcopy_tool" -O binary -j .probe.abi \
            "abi.$arch.o" \
            "abi.$arch.bin"
    fi

    "$objcopy_tool" -O binary -j .text \
        "syscall.$arch.o" \
        "syscall.$arch.text.bin"

    "$objcopy_tool" -O binary -j .text \
        "reloc.$arch.o" \
        "reloc.$arch.text.bin"

    "$objcopy_tool" -O binary -j "$ptrsection" \
        "reloc.$arch.o" \
        "reloc.$arch.pointer.bin"

    "$objcopy_tool" -O binary -j .data \
        "storage.$arch.o" \
        "storage.$arch.data.bin"

    "$objcopy_tool" -O binary -j .probe.layout \
        "storage.$arch.o" \
        "storage.$arch.layout.bin"

    "$objcopy_tool" -O binary -j "$rosection" \
        "storage.$arch.o" \
        "storage.$arch.rodata.bin"

    echo "$arch: Build completed"
}

build_target x86_64 gcc objcopy \
    -m64 -fcf-protection=none

build_target i386 gcc objcopy \
    -m32 -fcf-protection=none

build_target x32 gcc objcopy \
    -mx32 -fcf-protection=none

build_target aarch64 \
    aarch64-linux-gnu-gcc \
    aarch64-linux-gnu-objcopy \
    -march=armv8-a

build_target aarch64_be \
    aarch64-linux-gnu-gcc \
    aarch64-linux-gnu-objcopy \
    -march=armv8-a -mbig-endian

build_target armv7 \
    arm-linux-gnueabihf-gcc \
    arm-linux-gnueabihf-objcopy \
    -march=armv7-a -marm \
    -mfpu=vfpv3-d16 -mfloat-abi=hard

build_target rv64 \
    riscv64-linux-gnu-gcc \
    riscv64-linux-gnu-objcopy \
    -march=rv64imac -mabi=lp64

build_target rv32 \
    riscv64-linux-gnu-gcc \
    riscv64-linux-gnu-objcopy \
    -march=rv32imac -mabi=ilp32

echo "All 8 target builds completed."

#!/bin/sh

set -eu

linker=${LD:-ld}

tmp=$(mktemp -d)

trap 'rm -f -- "$tmp/missing.elf" "$tmp/duplicate.elf"; rmdir -- "$tmp"' EXIT

echo "Testing undefined symbol..."

if diagnostic=$(LC_ALL=C "$linker" \
    -m elf_x86_64 \
    -e experiment_entry \
    main.o add.o \
    -o "$tmp/missing.elf" 2>&1); then

    echo "Undefined symbol rejection: FAIL"
    exit 1
fi

printf '%s\n' "$diagnostic"

if printf '%s\n' "$diagnostic" |
    grep -q 'undefined reference.*multiply'; then

    echo "Undefined symbol rejection: PASS"
else
    echo "Unexpected linker error: FAIL"
    exit 1
fi

echo
echo "Testing duplicate definition..."

if diagnostic=$(LC_ALL=C "$linker" \
    -m elf_x86_64 \
    -e experiment_entry \
    main.o add.o add.o multiply.o \
    -o "$tmp/duplicate.elf" 2>&1); then

    echo "Duplicate definition rejection: FAIL"
    exit 1
fi

printf '%s\n' "$diagnostic"

if printf '%s\n' "$diagnostic" |
    grep -q 'multiple definition.*add'; then

    echo "Duplicate definition rejection: PASS"
else
    echo "Unexpected linker error: FAIL"
    exit 1
fi

echo
echo "GNU ld negative tests: 2/2 PASS"

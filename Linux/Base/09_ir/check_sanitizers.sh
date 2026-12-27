#!/bin/bash

set -euo pipefail

cd -- "$(dirname -- "$0")"

tmp=$(mktemp -d /tmp/ueec-ir-sanitizers.XXXXXX)

trap 'rm -rf -- "$tmp"' EXIT

export ASAN_OPTIONS=detect_leaks=1:halt_on_error=1
export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1

flags=(
    -std=c17
    -O1
    -g
    -Wall
    -Wextra
    -Wpedantic
    -Werror
    -fsanitize=address,undefined
    -fno-sanitize-recover=all
    -fno-omit-frame-pointer
    -fno-pie
    -fno-builtin-malloc
    -fno-builtin-calloc
    -fno-builtin-realloc
    -fno-builtin-free
    -I../08_elf_parser
)

sources=(
    ir_target.c
    ir_source.c
    ir_payload.c
    ir_section.c
    ir_symbol.c
    ir_relocation.c
    ir_module.c
    ir_validate.c
    ir_elf_validate.c
    ir_elf_import.c
    ../08_elf_parser/elf_ident.c
    ../08_elf_parser/elf_header.c
    ../08_elf_parser/elf_section.c
    ../08_elf_parser/elf_string.c
    ../08_elf_parser/elf_payload.c
    ../08_elf_parser/elf_symbol.c
    ../08_elf_parser/elf_relocation.c
)

tests=(
    test_ir_target
    test_ir_module
    test_ir_payload
    test_ir_section
    test_ir_module_sections
    test_ir_symbol
    test_ir_module_symbols
    test_ir_relocation
    test_ir_module_relocations
    test_ir_lifecycle
    test_ir_resource_limits
    test_ir_validate_sections
    test_ir_validate_graph
    test_ir_validate_elf_sections
    test_ir_validate_elf_symbols
    test_ir_validate_elf_relocations
    test_ir_import_sections
    test_ir_import_symbols
    test_ir_import_relocations
    test_ir_import_lifecycle
    test_ir_import_malformed
)

objects=()

for source in "${sources[@]}"; do

    object="$tmp/${source##*/}.o"

    gcc "${flags[@]}" \
        -c "$source" \
        -o "$object"

    objects+=("$object")
done

test_total=0

for test in "${tests[@]}"; do

    wrap=()

    case "$test" in
        test_ir_lifecycle|\
        test_ir_import_lifecycle|\
        test_ir_import_malformed)

            wrap=(
                -Wl,--wrap=malloc
                -Wl,--wrap=calloc
                -Wl,--wrap=realloc
                -Wl,--wrap=free
            )
            ;;
    esac

    gcc "${flags[@]}" \
        "$test.c" \
        "${objects[@]}" \
        "${wrap[@]}" \
        -no-pie \
        -o "$tmp/$test"

    echo
    echo "=== $test ==="

    if "$tmp/$test" >"$tmp/test.log" 2>&1; then

        tail -n 7 "$tmp/test.log"

        count=$(awk '
            $1 == "Passed:" { print $2 }
        ' "$tmp/test.log")

        [[ "$count" =~ ^[0-9]+$ ]]

        test_total=$((test_total + count))

        echo "$test sanitizer validation: PASS"

    else

        cat "$tmp/test.log"

        echo "$test sanitizer validation: FAIL"

        exit 1
    fi
done

relocatable=(
    ../01_write/*.o
    ../02_data/*.o
    ../03_bss/*.o
    ../04_functions/*.o
    ../06_multiple_objects/*.o
    ../07_multi_architecture/*.o
)

executables=(
    ../05_relocations/*.elf
    ../06_multiple_objects/*.elf
)

test "${#relocatable[@]}" -eq 49
test "${#executables[@]}" -eq 9

echo
echo "=== Sanitized ET_REL corpus ==="

"$tmp/test_ir_import_relocations" \
    --corpus "${relocatable[@]}"

echo
echo "=== Sanitized ET_EXEC rejection ==="

"$tmp/test_ir_import_relocations" \
    --reject-exec "${executables[@]}"

echo
echo "=== Sanitizer validation totals ==="

echo "Test programs:        ${#tests[@]}"
echo "Standard tests:       $test_total"
echo "ET_REL corpus:        49/49"
echo "ET_EXEC rejection:    9/9"
echo "Failed:               0"

echo "Stage 09 sanitizer validation: PASS"

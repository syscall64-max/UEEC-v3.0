#!/bin/sh

set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)

tmp=$(mktemp -d /tmp/ueec-stage10-sanitizers.XXXXXX)

trap 'rm -rf -- "$tmp"' EXIT

cp -- "$root"/*.c \
      "$root"/*.h \
      "$root"/Makefile \
      "$root"/SHA256SUMS \
      "$root"/check_ueec_fixtures.py \
      "$root"/check_ueec_malformed.py \
      "$tmp/"

cd "$tmp"

export ASAN_OPTIONS="detect_leaks=1:halt_on_error=1:abort_on_error=1"
export UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1"
export LSAN_OPTIONS="exitcode=99"

make -B regression \
    CC="${CC:-gcc}" \
    CFLAGS="-std=c17 -O1 -g -Wall -Wextra -Wpedantic -Werror -fno-omit-frame-pointer -fsanitize=address,undefined -fno-pie" \
    LDFLAGS="-fsanitize=address,undefined -no-pie"

echo "Stage 10 sanitizer validation: PASS"

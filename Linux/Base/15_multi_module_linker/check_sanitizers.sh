#!/usr/bin/env bash

set -eu

run=$(mktemp -d /tmp/ueec-stage15-sanitizers.XXXXXX)

log="$run/sanitizer.log"

echo "Validation directory: $run"

failed=0

if ASAN_OPTIONS="detect_leaks=1:halt_on_error=1:log_path=$run/asan" \
   UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1:log_path=$run/ubsan" \
   make -B check \
       CFLAGS="-std=c17 -O1 -g3 \
       -Wall -Wextra -Wpedantic -Werror \
       -fsanitize=address,undefined \
       -fno-sanitize-recover=all \
       -fno-omit-frame-pointer \
       -fno-pie -no-pie" \
       > "$log" 2>&1
then

    grep -E \
        '^===|^Passed:|^Failed:|^Total:|^All .*assertions:|regression: PASS' \
        "$log"

else

    tail -n 100 "$log"

    failed=1
fi

echo
echo "=== Sanitizer diagnostics ==="

if find "$run" -maxdepth 1 -type f \
    \( -name 'asan.*' -o -name 'ubsan.*' \) \
    -print | grep -q .
then

    find "$run" -maxdepth 1 -type f \
        \( -name 'asan.*' -o -name 'ubsan.*' \) \
        -exec cat {} +

    failed=1

else

    echo "Sanitizer diagnostic files: 0"

fi

if grep -E \
    'ERROR: AddressSanitizer|ERROR: LeakSanitizer|runtime error:|AddressSanitizer:DEADLYSIGNAL' \
    "$log"
then
    failed=1
fi

echo
echo "=== Restoring standard build ==="

if make -B all > "$run/rebuild.log" 2>&1
then
    echo "Standard build restored: PASS"
else
    cat "$run/rebuild.log"
    failed=1
fi

echo
echo "Validation logs: $run"

if [ "$failed" -ne 0 ]; then
    echo "Stage 15 sanitizer regression: FAIL"
    exit 1
fi

echo "Stage 15 sanitizer regression: PASS"

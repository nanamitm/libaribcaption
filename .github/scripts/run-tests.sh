#!/usr/bin/env bash
# Run the test executables that were built in a CMake build directory.
#
# Usage: run-tests.sh <build-dir> "<test names...>"
#
# Tests are looked up in <build-dir> (single-config generators) and
# <build-dir>/Release (multi-config generators such as Visual Studio).
# Tests that were not built for the current configuration are skipped.
# Exits non-zero if any test that ran failed.

set -u

build_dir=$1
tests=$2

out_dir="$build_dir/test-output"
mkdir -p "$out_dir"

failed=()
ran=0

for t in $tests; do
    exe=""
    for candidate in "$build_dir/$t" "$build_dir/$t.exe" "$build_dir/Release/$t" "$build_dir/Release/$t.exe"; do
        if [ -f "$candidate" ] && [ -x "$candidate" ]; then
            exe=$(cd "$(dirname "$candidate")" && pwd)/$(basename "$candidate")
            break
        fi
    done

    if [ -z "$exe" ]; then
        echo "--- $t: not built, skipped"
        continue
    fi

    echo "::group::$t"
    (cd "$out_dir" && "$exe")
    status=$?
    echo "::endgroup::"

    ran=$((ran + 1))
    if [ $status -eq 0 ]; then
        echo "--- $t: passed"
    else
        echo "--- $t: FAILED (exit $status)"
        failed+=("$t")
    fi
done

echo "Ran $ran test(s), ${#failed[@]} failed"
if [ $ran -eq 0 ]; then
    echo "No test executable was found in $build_dir"
    exit 1
fi
if [ ${#failed[@]} -ne 0 ]; then
    echo "Failed: ${failed[*]}"
    exit 1
fi

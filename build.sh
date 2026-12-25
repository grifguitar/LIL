#!/usr/bin/env bash
set -euo pipefail

if (( $# )); then
    echo "Usage: ./build.sh" >&2
    exit 2
fi
cd -- "$(dirname -- "$0")"
export CMAKE_BUILD_PARALLEL_LEVEL=${CMAKE_BUILD_PARALLEL_LEVEL:-2}
export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
if [[ $(uname -s) == Linux ]]; then
    export ASAN_OPTIONS=detect_leaks=1:halt_on_error=1
fi

check_build() {
    local dir=build/$1 type=$2 sanitize=$3
    echo "== $1 =="
    cmake -S . -B "$dir" -G Ninja -DCMAKE_BUILD_TYPE="$type" \
        -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DBUILD_TESTING=ON \
        -DLIL_ENABLE_SANITIZERS="$sanitize" -DLIL_ENABLE_COVERAGE=OFF
    local indexes
    indexes=$(cat "$dir/indexes.txt")
    cmake --build "$dir" --target lil_tests lil_benchmark
    if [[ $sanitize == ON && $(uname -s) == Linux ]]; then
        cmake --build "$dir" --target check-lsan
    fi
    ctest --test-dir "$dir" -N > "$dir/tests.txt"
    for index in ${indexes//,/ }; do
        grep -q "IndexTest.Stress/$index\$" "$dir/tests.txt" || {
            echo "Missing stress test for $index" >&2
            exit 1
        }
    done
    ctest --test-dir "$dir" --no-tests=error --output-on-failure --stop-on-failure \
        --parallel 1 --timeout 180 --output-junit "$PWD/$dir/results.xml"
}

check_build debug Debug ON
check_build release-sanitized Release ON
check_build release Release OFF
echo "All checks passed."

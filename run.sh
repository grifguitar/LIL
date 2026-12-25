#!/usr/bin/env bash
set -euo pipefail

root=$(CDPATH= cd "$(dirname "$0")" && pwd -P)
if [[ $# == 1 && $1 == --help ]]; then
    exec cat "$root/resources/help.txt"
fi

build="$root/build/bench"
export CMAKE_BUILD_PARALLEL_LEVEL=${CMAKE_BUILD_PARALLEL_LEVEL:-2}
cmake -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_TESTING=OFF -DLIL_ENABLE_SANITIZERS=OFF -DLIL_ENABLE_COVERAGE=OFF >&2
cmake --build "$build" --target lil_benchmark >&2

results="$root/build/results.csv"
tmp=$(mktemp "$results.XXXXXXXX")
trap 'rm -f -- "$tmp"' EXIT
if (( $# )); then
    "$build/lil_benchmark" "$@" > "$tmp"
else
    default_profile=("$build/lil_benchmark" -i student -k books64 --full)
    "${default_profile[@]}" > "$tmp"
    "${default_profile[@]}" --lower-bound | tail -n +2 >> "$tmp"
    "${default_profile[@]}" --mixed | tail -n +2 >> "$tmp"
    "${default_profile[@]}" --lower-bound --mixed | tail -n +2 >> "$tmp"
fi
mv -f -- "$tmp" "$results"
echo "[INFO] CSV сохранён в $results" >&2

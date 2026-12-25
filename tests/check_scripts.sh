#!/usr/bin/env bash
set -euo pipefail

cd -- "$(dirname -- "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
mkdir -p "$tmp/resources"
cp run.sh build.sh "$tmp/"
cp resources/help.txt "$tmp/resources/"
cd "$tmp"

if ./build.sh --invalid > /dev/null 2>&1; then
    echo "build.sh accepted an argument" >&2
    exit 1
fi
./run.sh --help > help.out
cmp resources/help.txt help.out
test ! -e build

mkdir -p build/bench
printf '#!/bin/sh\nexit 0\n' > cmake
cat > build/bench/lil_benchmark <<'BENCH'
#!/bin/bash
echo "$*" >> calls
echo header
if [[ ${FAIL_MIXED:-} && $* == *--mixed* ]]; then exit 1; fi
printf '%s\n' repeat1 repeat2 repeat3
BENCH
chmod +x cmake build/bench/lil_benchmark
export PATH="$tmp:$PATH"

./run.sh
diff -u - calls <<'PROFILES'
-i student -k books64 --full
-i student -k books64 --full --lower-bound
-i student -k books64 --full --mixed
-i student -k books64 --full --lower-bound --mixed
PROFILES
test "$(grep -c '^header$' build/results.csv)" = 1
test "$(wc -l < build/results.csv)" -eq 13
./run.sh -w zipf --layout right
test "$(tail -1 calls)" = "-w zipf --layout right"
test "$(wc -l < build/results.csv)" -eq 4
cp build/results.csv previous.csv
if FAIL_MIXED=1 ./run.sh; then
    echo "run.sh ignored a failed profile" >&2
    exit 1
fi
cmp previous.csv build/results.csv

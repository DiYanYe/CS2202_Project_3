#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ ! -x ./minicc ]]; then
    echo "缺少 ./minicc，请先运行 make" >&2
    exit 1
fi
base=${MINIC_ARTIFACTS:-artifacts}
mkdir -p "$base"
out=$(mktemp -d "$base/isa-XXXXXXXX")
echo "汇编输出 $out"
gcc --version > "$out/gcc-version.txt"
for program in mul loop mixed; do
    input="experiments/benchmarks/$program.c"
    cp "$input" "$out/"
    gcc -std=c11 -O2 -fwrapv -Dmain=minic_main -S "$input" -o "$out/$program.s"
    for mode in O0 O1; do
        ./minicc "-$mode" "$input" -o "$out/$program-$mode.ys"
        test -s "$out/$program-$mode.ys"
    done
done

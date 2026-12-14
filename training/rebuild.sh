#!/usr/bin/env bash
# Fit only on the two published seed tables. Never read a user profile.
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
root=$PWD
[[ -f build/data/dictionary.tsv.idx.da ]] || { echo "Run ./build.sh first" >&2; exit 2; }
cmake --build build/cmake --target arabizi-training --parallel "${JOBS:-4}"
tmp=$(mktemp -d "$root/build/fit.XXXXXXXX")
trap 'rm -rf -- "$tmp"' EXIT
ln -s "$root/build/data/dictionary.tsv.idx" "$tmp/dictionary.idx"
ln -s "$root/build/data/dictionary.tsv.idx.da" "$tmp/dictionary.idx.da"
awk -F '\t' 'NF==2 && $1!~/^#/ && !seen[$1]++ { print $1 }' \
    data/arabizi.tsv data/egyptian.tsv > "$tmp/keys"
cd -- "$tmp"
"$root/build/cmake/src/arabizi-training" dictionary.idx tokens.tsv < keys > candidates
python3 -I "$root/training/fit.py" "$root/data" phone_weights.h
mkdir -p "$root/build/training"
cp phone_weights.h "$root/build/training/"
if ! cmp "$root/src/core/phone_weights.h" phone_weights.h; then
    echo "Review the generated weights in build/training/phone_weights.h." >&2
    exit 1
fi
echo "The public seed tables reproduce the embedded ranking weights exactly."

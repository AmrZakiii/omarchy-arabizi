#!/usr/bin/env bash
# Run the staged addon against a private bus. No service restarts or downloads.
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
desktop=false
case "$*" in
    "") ;;
    --desktop) desktop=true ;;
    *) echo 'Usage: ./tools/test.sh [--desktop]' >&2; exit 2 ;;
esac
[[ -f build/home/.local/lib/fcitx5/arabizi.so ]] || { echo "Run ./build.sh first." >&2; exit 2; }
python3 tests/test_install.py
tests/install.sh
python3 tests/check.py --light
if [[ -e build/home/.local/share/fcitx5/arabizi/egyptian-ctc/arabizi-ctc ]]; then
    python3 tests/test_worker.py
    python3 tests/profiles.py
    python3 tests/check.py
fi
python3 tests/compare.py
if "$desktop"; then
    tests/wayland.sh
    tests/toolkits.sh
fi

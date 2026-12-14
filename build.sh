#!/usr/bin/env bash
# Reproducible local staging. No writes to the current Fcitx installation.
set -euo pipefail
cd -- "$(dirname -- "$0")"
fetch=()
smart=false
for arg in "$@"; do
    case "$arg" in
        --fetch) fetch=(--fetch) ;;
        --smart) smart=true ;;
        -h|--help)
            cat <<'USAGE'
Usage: ./build.sh [--fetch] [--smart]
Build, test and stage under build/home. Defaults to offline, light mode.
  --fetch   Download missing pinned public inputs into build/.
  --smart   Also prepare the optional Egyptian transformer for local use
            on Linux x86-64. Read model/SOURCES.md first.
Set JOBS to control parallel builds (default 4).
USAGE
            exit 0 ;;
        *) echo "Unknown option $arg. See ./build.sh --help." >&2; exit 2 ;;
    esac
done
if "$smart" && [[ $(uname -sm) != "Linux x86_64" ]]; then
    echo "The optional runtime currently requires Linux x86-64." >&2
    exit 2
fi
jobs=${JOBS:-4}
[[ $jobs =~ ^[1-9][0-9]*$ ]] || { echo 'JOBS must be a positive integer.' >&2; exit 2; }
for tool in python3 cmake ninja c++ pkg-config; do
    command -v "$tool" >/dev/null || { echo "Please install $tool first." >&2; exit 2; }
done
mkdir -p build
[[ ! -L build/home ]] || { echo "Refusing a symlink at build/home." >&2; exit 2; }
exec 9>build/.build.lock
flock -n 9 || { echo "Another build is already running." >&2; exit 1; }
tmp=$(mktemp -d "$PWD/build/staging.XXXXXXXX")
trap 'rm -rf -- "$tmp"' EXIT
python3 -I tools/data.py "${fetch[@]}"
cmake -S . -B build/cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
      -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_DATADIR=share
cmake --build build/cmake --parallel "$jobs"
python3 -I tools/data.py --compile
mkdir -m700 "$tmp/test-home" "$tmp/runtime"
if ! env -i HOME="$tmp/test-home" XDG_RUNTIME_DIR="$tmp/runtime" PATH=/usr/bin:/bin LANG=C.UTF-8 \
     ctest --test-dir build/cmake -j "$jobs" --output-on-failure >build/tests.log 2>&1; then
    tail -40 build/tests.log >&2
    exit 1
fi
tail -3 build/tests.log
mkdir -p "$tmp/home/.config/fcitx5"
DESTDIR='' cmake --install build/cmake --prefix "$tmp/home/.local" >build/install.log
profile=light
if "$smart"; then
    python3 -I model/prepare.py "${fetch[@]}" --stage "$tmp/home/.local/share/fcitx5/arabizi/egyptian-ctc"
    profile=smart
fi
# Publish only after verification, so failed builds keep the last working stage.
if [[ -e build/home ]]; then mv build/home "$tmp/previous"; fi
if ! mv "$tmp/home" build/home; then
    if [[ -e $tmp/previous ]]; then mv "$tmp/previous" build/home; fi
    exit 1
fi
printf 'Staged Egyptian Arabizi (%s) in build/home. Preview with ./setup.py plan\n' "$profile"

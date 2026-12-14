#!/usr/bin/env bash
# Exercise the published user installation on a real, isolated Fcitx bus.
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
sandbox=$(mktemp -d /tmp/arabizi-install.XXXXXXXX)
cleanup() {
    # Private portal mounts can outlive dbus-run-session by a few milliseconds.
    for _ in {1..100}; do
        if ! mountpoint -q "$sandbox/doc" && ! mountpoint -q "$sandbox/gvfs"; then
            rm -rf --one-file-system -- "$sandbox"
            return
        fi
        sleep .05
    done
    echo "Private mount still active in $sandbox. Skipped cleanup." >&2
    return 1
}
trap cleanup EXIT
mkdir -p "$sandbox/test home/.config/fcitx5"
cp tests/fixtures/config "$sandbox/test home/.config/fcitx5/config"
env -i PATH=/usr/bin:/bin HOME="$sandbox/test home" XDG_RUNTIME_DIR="$sandbox" \
    LANG=C.UTF-8 USER="$(id -un)" ARABIZI_LAB="$sandbox" \
    dbus-run-session -- bash -euo pipefail 2>"$sandbox/bus.log" <<'SESSION' || { tail -8 "$sandbox/bus.log" >&2; exit 1; }
[[ -n $DBUS_SESSION_BUS_ADDRESS && $HOME == "$XDG_RUNTIME_DIR/test home" ]]
[[ $ARABIZI_LAB == /tmp/arabizi-install.* && -z ${FCITX_ADDON_DIRS:-} && -z ${DISPLAY:-} && -z ${WAYLAND_DISPLAY:-} ]]
./setup.py plan >/dev/null
[[ ! -e $HOME/.local ]]
./setup.py install
./setup.py check
[[ ! -e $HOME/.config/fcitx5/profile ]]
start() {
    fcitx5 --disable notificationitem >"$ARABIZI_LAB/fcitx.log" 2>&1 </dev/null &
    server=$!
    for _ in {1..100}; do
        if fcitx5-remote --check -q >/dev/null 2>&1; then return; fi
        sleep .05
    done
    tail -8 "$ARABIZI_LAB/fcitx.log" >&2
    exit 1
}
stop() {
    if [[ -n ${server:-} ]]; then
        kill "$server" 2>/dev/null || true
        wait "$server" || true
        unset server
    fi
}
trap stop EXIT
group() {
    busctl --user --json=short call org.fcitx.Fcitx5 /controller org.fcitx.Fcitx.Controller1 \
        InputMethodGroupInfo s "$(fcitx5-remote -q)"
}
start
before=$(group)
./setup.py enable
./setup.py enable
active=$(group)
[[ $active == *'"arabizi"'* ]]
stop
start
[[ $(group) == "$active" ]]
fcitx5-remote -s arabizi
[[ $(fcitx5-remote -n) == arabizi ]]
./build/cmake/tests/verify-client --arabizi </dev/null >/dev/null
fcitx5-remote -s keyboard-us
./setup.py disable
./setup.py disable
[[ $(group) == "$before" ]]
stop
./setup.py uninstall
[[ ! -e $HOME/.local/lib/fcitx5/arabizi.so ]]
cmp tests/fixtures/config "$HOME/.config/fcitx5/config"
echo "User-local discovery, typing, group persistence and removal passed."
SESSION

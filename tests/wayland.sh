#!/usr/bin/bash
# Optional end-to-end test. All input goes to a disposable headless compositor.
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
for tool in sway swaymsg wtype foot fcitx5 fcitx5-remote dbus-run-session jq; do
    command -v "$tool" >/dev/null
done
test -s build/home/.local/lib/fcitx5/arabizi.so
sandbox=$(mktemp -d /tmp/arabizi-wayland.XXXXXXXX)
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
cp -a build/home "$sandbox/home"
cp tests/fixtures/config tests/fixtures/profile "$sandbox/home/.config/fcitx5/"
cd -- "$sandbox"
cat > sway.conf <<'SWAY'
xwayland disable
output * mode 1000x760
input type:keyboard xkb_layout us
default_border none
SWAY
# Drop the parent display, bus, user config and input-method environment.
env -i PATH=/usr/bin:/bin HOME="$PWD/home" XDG_RUNTIME_DIR="$PWD" USER="$(id -un)" LANG=C.UTF-8 \
    XDG_SESSION_TYPE=wayland XDG_CURRENT_DESKTOP=sway GTK_A11Y=none GIO_USE_VFS=local \
    FCITX_ADDON_DIRS="/usr/lib/fcitx5:$PWD/home/.local/lib/fcitx5" \
    dbus-run-session -- bash -euo pipefail >"$sandbox/bus.log" 2>&1 <<'WAYLAND' || { tail -12 bus.log >&2; exit 1; }
[[ -z ${DISPLAY:-} && -z ${WAYLAND_DISPLAY:-} && "$PWD" == /tmp/arabizi-wayland.* ]]
[[ "$HOME" == "$PWD/home" && "$XDG_RUNTIME_DIR" == "$PWD" ]]
ulimit -c 0
WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 sway -c "$PWD/sway.conf" >sway.log 2>&1 </dev/null &
sw=$!
stop_display() {
    for process in ${foot_pid:-} ${fc:-} ${kb:-} "$sw"; do
        kill "$process" 2>/dev/null || true
        wait "$process" || true
    done
}
trap stop_display EXIT
for _ in {1..100}; do
    WAYLAND_DISPLAY=$(find "$PWD" -maxdepth 1 -type s -name 'wayland-*' -printf '%f' -quit)
    SWAYSOCK=$(find "$PWD" -maxdepth 1 -type s -name "sway-ipc.*.$sw.sock" -print -quit)
    if [[ -S "$PWD/$WAYLAND_DISPLAY" && -S "$SWAYSOCK" ]]; then break; fi
    sleep .05
done
[[ -S "$PWD/$WAYLAND_DISPLAY" && -S "$SWAYSOCK" ]]
export WAYLAND_DISPLAY SWAYSOCK
dbus-update-activation-environment WAYLAND_DISPLAY XDG_CURRENT_DESKTOP
wtype -s 60000 </dev/null &
kb=$!
fcitx5 --disable notificationitem >fcitx.log 2>&1 </dev/null &
fc=$!
for _ in {1..80}; do
    if fcitx5-remote --check -q >/dev/null 2>&1; then break; fi
    sleep .05
done
# Collect our own fixture bytes directly from a terminal with no shell.
foot --title=Arabizi-test python3 -c 'import os, tty
tty.setraw(0)
with open("fixture.txt","wb",buffering=0) as result:
    while data := os.read(0,256):
        result.write(data)' >foot.log 2>&1 </dev/null &
foot_pid=$!
for _ in {1..80}; do
    [[ -f fixture.txt ]] && break
    sleep .05
done
sleep .3
[[ -f fixture.txt && $(swaymsg -t get_tree | jq -r '..|objects|select(.focused? == true)|.name') == Arabizi-test ]]
fcitx5-remote -s arabizi
sleep .3
[[ $(fcitx5-remote -n) == arabizi ]]
phrase=''
for _ in {1..10}; do phrase+='eb3atlo eb3atlha '; done
for delay in 9 13 7 16; do
    wtype -d "$delay" "$phrase" -s 180 -k Return -s 120
done
wtype -d 26 '2oleely 7aga so2al 4okran ta2reban 12:30 abc123 ' -s 300
wtype -d 15 'zizoosh' -k F2 -s 540 -d 20 'zyzwsh' -k Return -s 180 -d 16 ' zizoosh ' -s 200
python3 - <<'VERIFY'
from pathlib import Path
result = Path("fixture.txt").read_bytes().decode()
expected = ("ابعتله ابعتلها " * 10 + "\r") * 4 + "قوليلي حاجة سؤال شكرا تقريبا 12:30 abc123 زيزوش زيزوش "
if result != expected:
    raise SystemExit(f"Terminal test failed. Received {len(result.split())} of 89 words.")
prefs = Path("home/.config/fcitx5/arabizi/personal.tsv").read_text().splitlines()
assert [p for p in prefs if not p.startswith("#")] == ["zizoosh\tزيزوش"]
print("Wayland terminal passed 80 rapid words, 7 digit cases, a new spelling and its repeat.")
VERIFY
WAYLAND
grep -F "Wayland terminal passed" "$sandbox/bus.log"

#!/usr/bin/bash
# Test only the widgets we create, on isolated virtual Wayland and X11 displays.
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
sandbox=$(mktemp -d /tmp/arabizi-widgets.XXXXXXXX)
cleanup() {
    for _ in {1..100}; do
        if ! mountpoint -q "$sandbox/doc" && ! mountpoint -q "$sandbox/gvfs"; then
            rm -rf --one-file-system -- "$sandbox"
            return
        fi
        sleep .05
    done
    echo "Waiting for a private mount to disappear in $sandbox" >&2
    return 1
}
trap cleanup EXIT
cp -a build/home "$sandbox/home"
cp tests/fixtures/config tests/fixtures/profile "$sandbox/home/.config/fcitx5/"
cp tests/toolkit.py "$sandbox/"
cd -- "$sandbox"
cat >sway.conf <<'SWAY'
xwayland disable
output * mode 1100x700
input type:keyboard xkb_layout us
default_border none
SWAY
cat >session.sh <<'TEST'
set -euo pipefail
[[ "$PWD" == /tmp/arabizi-widgets.* && "$ARABIZI_LAB" == "$PWD" ]]
[[ "$HOME" == "$PWD/home" && "$XDG_RUNTIME_DIR" == "$PWD" && -n $DBUS_SESSION_BUS_ADDRESS ]]
ulimit -c 0
stop() {
    for process in ${widget:-} ${fc:-} ${kb:-} ${sw:-}; do
        kill "$process" 2>/dev/null || true
        wait "$process" || true
    done
}
trap stop EXIT
if [[ $XDG_SESSION_TYPE == wayland ]]; then
    [[ -z ${WAYLAND_DISPLAY:-} && -z ${DISPLAY:-} ]]
    WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 sway -c "$PWD/sway.conf" >sway.log 2>&1 </dev/null &
    sw=$!
    for _ in {1..100}; do
        WAYLAND_DISPLAY=$(find "$PWD" -maxdepth 1 -type s -name 'wayland-*' -printf '%f' -quit)
        SWAYSOCK=$(find "$PWD" -maxdepth 1 -type s -name "sway-ipc.*.$sw.sock" -print -quit)
        if [[ -S "$PWD/$WAYLAND_DISPLAY" && -S "$SWAYSOCK" ]]; then break; fi
        sleep .05
    done
    [[ -S "$PWD/$WAYLAND_DISPLAY" && -S "$SWAYSOCK" ]]
    export WAYLAND_DISPLAY SWAYSOCK QT_QPA_PLATFORM=wayland GDK_BACKEND=wayland
    wtype -s 45000 </dev/null &
    kb=$!
else
    [[ $XDG_SESSION_TYPE == x11 && -n $DISPLAY && -z ${WAYLAND_DISPLAY:-} ]]
    export QT_QPA_PLATFORM=xcb GDK_BACKEND=x11 GTK_IM_MODULE=fcitx
fi
fcitx5 --disable notificationitem >fcitx.log 2>&1 </dev/null &
fc=$!
for _ in {1..100}; do
    if fcitx5-remote --check -q >/dev/null 2>&1; then break; fi
    sleep .05
done
sample='2oleely 7aga so2al eb3atlo 4okran ta2reban abc123 12:30 '
want='قوليلي حاجة سؤال ابعتله شكرا تقريبا abc123 12:30 '
for kind in gtk qt; do
    title="Arabizi-$kind-test"
    python3 toolkit.py "$kind" </dev/null >"$kind.log" 2>&1 &
    widget=$!
    for _ in {1..100}; do
        if [[ $XDG_SESSION_TYPE == wayland ]]; then
            [[ $(swaymsg -t get_tree | jq -r '..|objects|select(.focused? == true)|.name') == "$title" ]] && break
        elif win=$(xdotool search --onlyvisible --name "^$title$" |head -1) && [[ -n $win ]]; then
            xdotool windowfocus --sync "$win"
            break
        fi
        sleep .05
    done
    sleep .35
    fcitx5-remote -s arabizi
    sleep .5
    [[ $(fcitx5-remote -n) == arabizi ]]
    if [[ $XDG_SESSION_TYPE == wayland ]]; then
        [[ $(swaymsg -t get_tree | jq -r '..|objects|select(.focused? == true)|.name') == "$title" ]]
        wtype -d 32 "$sample" -s 250
    else
        [[ $(xdotool getwindowfocus getwindowname) == "$title" ]]
        xdotool type --delay 48 -- "$sample"
        sleep .3
    fi
    printf '%s %s [%s]\n' "$XDG_SESSION_TYPE" "$kind" "$(cat "$kind.txt")"
    [[ "$(cat "$kind.txt")" == "$want" ]]
    kill "$widget"
    wait "$widget" || true
    unset widget
done
TEST
for backend in wayland x11; do
    runner=()
    if [[ $backend == x11 ]]; then runner=(xvfb-run -a -s "-screen 0 1100x700x24 -nolisten tcp"); fi
    env -i PATH=/usr/bin:/bin HOME="$PWD/home" XDG_RUNTIME_DIR="$PWD" ARABIZI_LAB="$PWD" \
        USER="$(id -un)" LANG=C.UTF-8 QT_IM_MODULE=fcitx XMODIFIERS=@im=fcitx GTK_A11Y=none \
        XDG_SESSION_TYPE="$backend" GIO_USE_VFS=local FCITX_ADDON_DIRS="/usr/lib/fcitx5:$PWD/home/.local/lib/fcitx5" \
        "${runner[@]}" dbus-run-session -- bash session.sh >"$backend.log" 2>&1 || {
            tail -n 4 "$backend.log" gtk.log qt.log fcitx.log 2>/dev/null || true
            exit 1
        }
    grep -E "^$backend (gtk|qt) " "$backend.log"
done

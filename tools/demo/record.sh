#!/usr/bin/env bash
# This helper only runs inside the separate bus and runtime created by demo.sh.
set -euo pipefail
[[ $PWD == /tmp/arabizi-demo.* && $ARABIZI_LAB == "$PWD" && $HOME == "$PWD/home" ]]
[[ $XDG_RUNTIME_DIR == "$PWD" && -z ${DISPLAY:-} && -z ${WAYLAND_DISPLAY:-} ]]
[[ -n $DBUS_SESSION_BUS_ADDRESS && $XDG_SESSION_TYPE == wayland ]]
ulimit -c 0
stop() {
    for pid in ${widget:-} ${fc:-} ${keyboard:-} ${sw:-}; do
        kill "$pid" 2>/dev/null || true
        wait "$pid" || true
    done
}
trap stop EXIT
WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 sway -c "$PWD/sway.conf" >sway.log 2>&1 </dev/null &
sw=$!
for _ in {1..100}; do
    WAYLAND_DISPLAY=$(find "$PWD" -maxdepth 1 -type s -name 'wayland-*' -printf '%f' -quit)
    SWAYSOCK=$(find "$PWD" -maxdepth 1 -type s -name "sway-ipc.*.$sw.sock" -print -quit)
    if [[ -S $PWD/$WAYLAND_DISPLAY && -S $SWAYSOCK ]]; then break; fi
    sleep .05
done
[[ -S $PWD/$WAYLAND_DISPLAY && -S $SWAYSOCK ]]
export WAYLAND_DISPLAY SWAYSOCK
wtype -s 85000 </dev/null &
keyboard=$!
fcitx5 --disable notificationitem >fcitx.log 2>&1 </dev/null &
fc=$!
for _ in {1..100}; do
    if fcitx5-remote --check -q >/dev/null 2>&1; then break; fi
    sleep .05
done
guide() {
    printf '%s|%s\n' "$1" "$2" >guide.tmp
    mv guide.tmp guide
}
focused() {
    [[ $(swaymsg -t get_tree | jq -r '..|objects|select(.focused? == true)|.name') == Arabizi-Demo ]]
}
guide "2oleely" "Type the way you say it"
python3 -I demo/window.py >window.log 2>&1 </dev/null &
widget=$!
for _ in {1..100}; do
    if focused && [[ -f committed.txt ]]; then break; fi
    sleep .06
done
focused
sleep .4
fcitx5-remote -s arabizi
sleep .4
[[ $(fcitx5-remote -n) == arabizi ]]
i=0
timeline=lead
frame() {
    sleep .14
    focused || { echo "Unexpected focus in test display" >&2; exit 1; }
    i=$((i+1))
    grim "frames/$i.png"
    printf "file '%s.png'\nduration %s\n" "$i" "$1" >>"frames/$timeline"
}
type_word() {
    local word=$1 hint=$2
    guide "$word" "$hint"
    for ((n=0; n<${#word}; n++)); do
        wtype -- "${word:n:1}"
        if ((n+1 == ${#word})); then
            timeline=main
            frame 1.04
        else
            frame 0.16
        fi
    done
}
accept() {
    guide Space "Insert the highlighted word"
    frame 0.32
    wtype -k space
    frame "$1"
    [[ $(cat committed.txt) == "$2 " ]] || { echo "Unexpected demo output" >&2; exit 1; }
}
type_word 2oleely "Your draft stays in Latin letters"
[[ ! -s committed.txt ]]
guide Tab "Browse Arabic suggestions"
wtype -k Tab
frame 0.80
guide "←" "Go back to the first suggestion"
wtype -k Left
frame 0.68
accept 0.60 "قوليلي"
type_word 7aga "Use numbers for Arabic sounds"
accept 1.28 "قوليلي حاجة"
wtype -M ctrl -k a -m ctrl -k BackSpace
sleep .12
[[ ! -s committed.txt ]]
type_word eb3atlo "Egyptian spellings work offline"
accept 1.32 "ابعتله"
# Begin the GIF at a complete word. At the end it loops from the
# partial Latin draft into the same highlighted word, without a jump.
(
    cd frames
    { echo "ffconcat version 1.0"; cat lead main; tail -2 main | head -1; } >clip.ffconcat
    { echo "ffconcat version 1.0"; cat main lead; tail -2 lead | head -1; } >loop.ffconcat
)
echo "The GTK field confirmed قوليلي حاجة and ابعتله with no premature commit."

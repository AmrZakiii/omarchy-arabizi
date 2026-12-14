#!/usr/bin/bash
set -euo pipefail
# Run only under check.py, on a fresh private bus with no desktop connection.
[[ -n $ARABIZI_LAB && "$XDG_RUNTIME_DIR" == "$ARABIZI_LAB" && "$HOME" == "$ARABIZI_LAB/home" ]]
[[ -z ${WAYLAND_DISPLAY:-} && -z ${DISPLAY:-} && -n "$DBUS_SESSION_BUS_ADDRESS" ]]
fcitx5 --disable notificationitem >"$ARABIZI_LAB/fcitx.log" 2>&1 </dev/null &
server=$!
trap 'kill "$server" 2>/dev/null || true; wait "$server" || true' EXIT
for _ in {1..80};do
    if fcitx5-remote --check -q >/dev/null 2>&1;then break;fi
    sleep .04
done
"$ARABIZI_LAB/probe"
if [[ ${ARABIZI_COMPARE:-} == 1 ]]; then exit 0; fi
grep -E '^VmRSS:' "/proc/$server/status" >&2
fcitx5-remote -s keyboard-us
model=()
if [[ -f "$HOME/.local/share/fcitx5/arabizi/egyptian-ctc/egyptian.onnx" ]]; then model=(--model); fi
./build/cmake/tests/verify-client "${model[@]}" </dev/null >&2

prefs="$HOME/.config/fcitx5/arabizi/personal.tsv"
[[ "$(stat -c '%a' "$prefs")" == 600 ]]
[[ "$(grep -v '^#' "$prefs")" == $'zizoosh\tزيزوش' ]]
./tools/prefer.py eb3atlo ابعتله >&2
grep -qxF $'eb3atlo\tابعتله' "$prefs"
fcitx5-remote -s arabizi
./build/cmake/tests/verify-client --arabizi </dev/null >&2
./tools/prefer.py --forget eb3atlo >&2
[[ "$(grep -v '^#' "$prefs")" == $'zizoosh\tزيزوش' ]]
[[ "$(stat -c '%a' "$prefs")" == 600 ]]
echo 'Personal file and CLI checks passed.' >&2

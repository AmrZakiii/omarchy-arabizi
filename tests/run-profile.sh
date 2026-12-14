#!/usr/bin/bash
# This uses the temporary bus and profile created by tests/profiles.py.
set -euo pipefail
[[ -n $ARABIZI_LAB && "$XDG_RUNTIME_DIR" == "$ARABIZI_LAB" && "$HOME" == "$ARABIZI_LAB/home" ]]
[[ -z ${WAYLAND_DISPLAY:-} && -z ${DISPLAY:-} && -n "$DBUS_SESSION_BUS_ADDRESS" ]]
fcitx5 --disable notificationitem >"$ARABIZI_LAB/fcitx.log" 2>&1 </dev/null &
server=$!
trap 'kill "$server" 2>/dev/null || true; wait "$server" || true' EXIT
for _ in {1..80};do
    if fcitx5-remote --check -q >/dev/null 2>&1;then break;fi
    sleep .04
done
if [[ $EXPECT_MODEL == 1 ]]; then
    ./build/cmake/tests/verify-client --model </dev/null
    if [[ ${TEST_EXPIRY:-0} == 1 ]]; then
        python3 tests/expire.py >&2
    fi
    fcitx5-remote -s arabizi
    ./build/cmake/tests/verify-client --model --arabizi </dev/null
else
    ./build/cmake/tests/verify-client </dev/null
fi

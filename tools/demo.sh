#!/usr/bin/env bash
# Capture real GTK preedit and Fcitx candidates on a private Wayland display.
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
for tool in sway swaymsg wtype jq grim ffmpeg dbus-run-session fcitx5 fcitx5-remote; do
    command -v "$tool" >/dev/null || { echo "Missing $tool" >&2; exit 2; }
done
[[ -s build/home/.local/lib/fcitx5/arabizi.so ]] || { echo "Run ./build.sh first." >&2; exit 1; }
sandbox=$(mktemp -d /tmp/arabizi-demo.XXXXXXXX)
cleanup() {
    for _ in {1..100}; do
        if ! mountpoint -q "$sandbox/doc" && ! mountpoint -q "$sandbox/gvfs"; then
            rm -rf --one-file-system -- "$sandbox"
            return
        fi
        sleep .05
    done
    echo "Private mount still active in $sandbox. Skipped cleanup." >&2
}
trap cleanup EXIT
mkdir -p "$sandbox/home/.config/fcitx5/conf" "$sandbox/frames" docs/media dist
# Record the default light build even if an optional model is staged.
cp -a build/home/.local "$sandbox/home/"
rm -rf -- "$sandbox/home/.local/share/fcitx5/arabizi/egyptian-ctc"
cp tests/fixtures/{config,profile} "$sandbox/home/.config/fcitx5/"
cp -r tools/demo "$sandbox/"
cp resources/fcitx-arabizi.svg "$sandbox/icon.svg"
cat >"$sandbox/home/.config/fcitx5/conf/classicui.conf" <<'THEME'
Theme=arabizi-light
DarkTheme=arabizi-light
UseDarkTheme=False
UseAccentColor=False
Font="Noto Sans Arabic UI Medium 21"
THEME
cat >"$sandbox/sway.conf" <<'SWAY'
xwayland disable
output * mode 960x540
input type:keyboard xkb_layout us
default_border none
seat * hide_cursor 1
SWAY
(
    cd -- "$sandbox"
    env -i PATH=/usr/bin:/bin HOME="$PWD/home" XDG_RUNTIME_DIR="$PWD" ARABIZI_LAB="$PWD" \
        USER="$(id -un)" LANG=C.UTF-8 XDG_SESSION_TYPE=wayland XDG_CURRENT_DESKTOP=sway \
        GTK_A11Y=none GIO_USE_VFS=local GDK_BACKEND=wayland GSK_RENDERER=cairo \
        FCITX_ADDON_DIRS="/usr/lib/fcitx5:$PWD/home/.local/lib/fcitx5" \
        dbus-run-session -- bash demo/record.sh >bus.log 2>&1 || {
        tail -8 bus.log window.log fcitx.log sway.log 2>/dev/null || true
        exit 1
    }
    grep -F "The GTK field confirmed" bus.log
)
if [[ ${KEEP_FRAMES:-0} == 1 ]]; then
    mkdir -p build
    saved=$(mktemp -d "$PWD/build/frames.XXXXXXXX")
    cp "$sandbox/frames/"* "$saved/"
    echo "Review frames in $saved"
fi
# Per-frame holds keep the draft, popup and final text readable at small sizes.
ffmpeg -v error -y -f concat -safe 0 -i "$sandbox/frames/loop.ffconcat" \
    -filter_complex 'split[a][b];[a]palettegen=max_colors=224[p];[b][p]paletteuse=dither=bayer:bayer_scale=5:diff_mode=rectangle' \
    -fps_mode vfr -loop 0 "$sandbox/typing.gif"
ffmpeg -v error -y -f concat -safe 0 -i "$sandbox/frames/clip.ffconcat" \
    -vf 'fps=25,format=yuv420p' -c:v libx264 -crf 16 -preset medium \
    -movflags +faststart "$sandbox/arabizi-demo.mp4"
cp "$sandbox/typing.gif" docs/media/
cp "$sandbox/arabizi-demo.mp4" dist/
echo "Saved docs/media/typing.gif and dist/arabizi-demo.mp4."

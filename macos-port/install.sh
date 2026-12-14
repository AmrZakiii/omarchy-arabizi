#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN_DIR="$HOME/.local/bin"
SHARE_DIR="$HOME/.local/share/arabizi"
SERVICES_DIR="$HOME/Library/Services"
WORKFLOW_NAME="Convert Arabizi to Arabic.workflow"
WORKFLOW_SRC="$SCRIPT_DIR/macos/$WORKFLOW_NAME"

APPS_DIR="$HOME/Applications"
LAUNCH_AGENTS_DIR="$HOME/Library/LaunchAgents"
HOTKEY_APP_NAME="Arabizi Hotkey.app"
HOTKEY_EXECUTABLE="ArabiziHotkey"
HOTKEY_LABEL="com.arabizi-mac.hotkey"
HOTKEY_BUILD_SCRIPT="$SCRIPT_DIR/hotkey/build.sh"
HOTKEY_APP_SRC="$SCRIPT_DIR/hotkey/build/$HOTKEY_APP_NAME"
HOTKEY_APP_DEST="$APPS_DIR/$HOTKEY_APP_NAME"
LAUNCH_AGENT_PLIST="$LAUNCH_AGENTS_DIR/$HOTKEY_LABEL.plist"

if [[ ! -x "$SCRIPT_DIR/arabizi" ]]; then
  CMAKE_BIN="$(command -v cmake || true)"
  if [[ -z "$CMAKE_BIN" ]]; then
    for candidate in /opt/homebrew/bin/cmake /usr/local/bin/cmake; do
      if [[ -x "$candidate" ]]; then
        CMAKE_BIN="$candidate"
        break
      fi
    done
  fi
  if [[ -z "$CMAKE_BIN" ]]; then
    echo "error: cmake not found; please install CMake to build arabizi" >&2
    exit 1
  fi
  echo "Building arabizi..."
  "$CMAKE_BIN" -S "$SCRIPT_DIR" -B "$SCRIPT_DIR/build" -DCMAKE_BUILD_TYPE=Release
  "$CMAKE_BIN" --build "$SCRIPT_DIR/build" --parallel 4
fi

DATA_FILES=(
  arabizi.tsv
  egyptian.tsv
  dictionary.tsv
  dictionary.tsv.idx
  dictionary.tsv.idx.da
)

if [[ ! -f "$SCRIPT_DIR/data/dictionary.tsv" || ! -f "$SCRIPT_DIR/data/dictionary.tsv.idx" || ! -f "$SCRIPT_DIR/data/dictionary.tsv.idx.da" ]]; then
  if ! command -v python3 >/dev/null 2>&1; then
    echo "error: python3 not found; please install Python 3 to fetch and compile dictionary data" >&2
    exit 1
  fi
  echo "Fetching and compiling dictionary data..."
  python3 "$SCRIPT_DIR/tools/data.py" --fetch
  python3 "$SCRIPT_DIR/tools/data.py" --compile
fi

for f in "${DATA_FILES[@]}"; do
  if [[ ! -f "$SCRIPT_DIR/data/$f" ]]; then
    echo "error: missing runtime data file: $SCRIPT_DIR/data/$f" >&2
    exit 1
  fi
done

if [[ ! -d "$WORKFLOW_SRC" ]]; then
  echo "error: missing workflow bundle: $WORKFLOW_SRC" >&2
  exit 1
fi

if [[ ! -f "$HOTKEY_BUILD_SCRIPT" ]]; then
  echo "error: missing hotkey build script: $HOTKEY_BUILD_SCRIPT" >&2
  exit 1
fi

bash "$HOTKEY_BUILD_SCRIPT"

install -d "$BIN_DIR" "$SHARE_DIR" "$SERVICES_DIR" "$APPS_DIR" "$LAUNCH_AGENTS_DIR"

install -m 0755 "$SCRIPT_DIR/arabizi" "$BIN_DIR/arabizi"

# Copy with timestamps preserved (and dictionary.tsv before .idx) so the
# binary's mtime freshness check keeps using the mmap dictionary.tsv.idx.
for f in "${DATA_FILES[@]}"; do
  cp -p "$SCRIPT_DIR/data/$f" "$SHARE_DIR/$f"
  chmod 0644 "$SHARE_DIR/$f"
done

rm -rf "$SERVICES_DIR/$WORKFLOW_NAME"
cp -R "$WORKFLOW_SRC" "$SERVICES_DIR/$WORKFLOW_NAME"

/System/Library/CoreServices/pbs -update

GUI_DOMAIN="gui/$(id -u)"
launchctl bootout "$GUI_DOMAIN/$HOTKEY_LABEL" 2>/dev/null || true

rm -rf "$HOTKEY_APP_DEST"
cp -R "$HOTKEY_APP_SRC" "$HOTKEY_APP_DEST"

cat > "$LAUNCH_AGENT_PLIST" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>Label</key>
	<string>${HOTKEY_LABEL}</string>
	<key>ProgramArguments</key>
	<array>
		<string>${HOTKEY_APP_DEST}/Contents/MacOS/${HOTKEY_EXECUTABLE}</string>
	</array>
	<key>RunAtLoad</key>
	<true/>
	<key>KeepAlive</key>
	<false/>
</dict>
</plist>
EOF

launchctl bootout "$GUI_DOMAIN" "$LAUNCH_AGENT_PLIST" 2>/dev/null || true
launchctl bootstrap "$GUI_DOMAIN" "$LAUNCH_AGENT_PLIST"

cat <<'EOF'
Installed arabizi:
  Binary:       ~/.local/bin/arabizi
  Data:         ~/.local/share/arabizi/
  Service:      ~/Library/Services/Convert Arabizi to Arabic.workflow
  Hotkey app:   ~/Applications/Arabizi Hotkey.app
  LaunchAgent:  ~/Library/LaunchAgents/com.arabizi-mac.hotkey.plist

Next steps:
1. Allow "Arabizi Hotkey" under System Settings -> Privacy & Security -> Accessibility
   so the global hotkey (Control+Option+Command+A) can copy and paste in any app.
   Note: each rebuild/reinstall re-signs the app ad-hoc, so macOS may need the
   "Arabizi Hotkey" entry toggled off/on (or removed and re-added) in Accessibility.
2. (Optional) Assign a keyboard shortcut for the Quick Action:
   System Settings -> Keyboard -> Keyboard Shortcuts -> Services -> Text -> "Convert Arabizi to Arabic"
3. For terminal use, make sure ~/.local/bin is on your PATH, e.g. in ~/.zshrc:
   export PATH="$HOME/.local/bin:$PATH"
EOF

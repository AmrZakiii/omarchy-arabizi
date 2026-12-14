#!/usr/bin/env bash
set -euo pipefail

BIN_PATH="$HOME/.local/bin/arabizi"
SHARE_DIR="$HOME/.local/share/arabizi"
WORKFLOW_PATH="$HOME/Library/Services/Convert Arabizi to Arabic.workflow"
HOTKEY_LABEL="com.arabizi-mac.hotkey"
LAUNCH_AGENT_PLIST="$HOME/Library/LaunchAgents/$HOTKEY_LABEL.plist"
HOTKEY_APP_PATH="$HOME/Applications/Arabizi Hotkey.app"

DATA_FILES=(
  arabizi.tsv
  egyptian.tsv
  dictionary.tsv
  dictionary.tsv.idx
  dictionary.tsv.idx.da
)

rm -f "$BIN_PATH"

for f in "${DATA_FILES[@]}"; do
  rm -f "$SHARE_DIR/$f"
done
rmdir "$SHARE_DIR" 2>/dev/null || true

rm -rf "$WORKFLOW_PATH"

GUI_DOMAIN="gui/$(id -u)"
launchctl bootout "$GUI_DOMAIN/$HOTKEY_LABEL" 2>/dev/null || true
launchctl bootout "$GUI_DOMAIN" "$LAUNCH_AGENT_PLIST" 2>/dev/null || true
rm -f "$LAUNCH_AGENT_PLIST"
rm -rf "$HOTKEY_APP_PATH"

/System/Library/CoreServices/pbs -update

echo "Uninstalled arabizi binary, runtime data, Quick Action, and Arabizi Hotkey app."
echo "Note: ~/.config/arabizi/personal.tsv (if present) was left untouched."

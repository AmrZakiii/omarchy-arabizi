<p align="center">
  <img src="docs/images/banner.png" width="860" alt="Arabizi for macOS. Blue Control, Option, Command and A keycaps point to an orange ع keycap above the Nile at sunset.">
</p>

# Arabizi for macOS

Convert Egyptian Arabizi (`3araby`, `saba7 el 5eir`) into Arabic script from the terminal or any Mac app.

<p dir="rtl" lang="ar-EG">اكتب فرانكو في أي برنامج على الماك، حدده، ودوس ⌃⌥⌘A يتحول عربي.</p>

macOS port of [omarchy-arabizi](https://github.com/salemsayed/omarchy-arabizi) by salemsayed (Light mode).

<p align="center">
  <img src="docs/images/hotkey-demo.gif" width="760" alt="TextEdit: typing Saba7 el 5eir ya 7abibi, ezayak?, selecting it and pressing Control-Option-Command-A turns it into صباح الخير يا حبيبي، إزيك؟">
</p>

## Demo

### Global hotkey (`⌃⌥⌘A`) in TextEdit

| Before | After |
| --- | --- |
| ![TextEdit before conversion](docs/images/textedit-before.jpg) | ![TextEdit after conversion](docs/images/textedit-after.jpg) |

### Global hotkey (`⌃⌥⌘A`) in WhatsApp

| Before | After |
| --- | --- |
| ![WhatsApp before conversion](docs/images/whatsapp-before.jpg) | ![WhatsApp after conversion](docs/images/whatsapp-after.jpg) |

### Right-click Quick Action in TextEdit

![TextEdit Services menu showing Convert Arabizi to Arabic](docs/images/textedit-services-menu.jpg)

## Three ways to use it

1. **CLI (`arabizi`)** — Reads Arabizi from arguments or `stdin` and prints Arabic to `stdout`.
2. **Quick Action ("Convert Arabizi to Arabic")** — Right-click selected text → **Services → Convert Arabizi to Arabic** to replace it in place. Works in apps that support the macOS Services menu (such as TextEdit, Notes, and Mail), **not** in WhatsApp.
3. **Arabizi Hotkey (`⌃⌥⌘A`)** — A lightweight menu-bar helper (`ع` icon, no Dock icon). Press `⌃⌥⌘A` in **any** app (including WhatsApp): it copies your selection, converts it with `arabizi`, pastes the Arabic back, and restores your original clipboard.

## CLI examples

```bash
echo "ana 3ayez a7ki 3araby" | arabizi
# أنا عايز أحكي عربي

arabizi saba7 el 5eir
# صباح الخير

printf 'ezayak ya 7abibi?\nkol sana w enta tayeb\n' | arabizi
# إزيك يا حبيبي؟
# كل سنة وأنت طيب
```

## Requirements

- macOS 13+ (tested on Apple Silicon: macOS 27, M2)
- Xcode Command Line Tools (`xcode-select --install`)
- CMake (`brew install cmake`)
- `python3`
- Internet access on first install (the dictionary, ~47 MB, is downloaded and SHA-256 checked by `tools/data.py`)

## Install

From a fresh clone (no `sudo` required):

```bash
git clone https://github.com/AmrZakiii/omarchy-arabizi
cd omarchy-arabizi/macos-port
./install.sh
```

Then grant Accessibility permission so the global hotkey can copy and paste in any app:

1. Open **System Settings → Privacy & Security → Accessibility**.
2. Enable **Arabizi Hotkey**.

### What `install.sh` installs and where

`install.sh` builds `arabizi` (if needed), fetches and compiles the SHA-256-verified dictionary data (if missing), builds `Arabizi Hotkey.app`, and installs everything into user-local directories:

| Component | Installed path |
| --- | --- |
| CLI binary | `~/.local/bin/arabizi` |
| Dictionary & spelling data | `~/.local/share/arabizi/` |
| Quick Action | `~/Library/Services/Convert Arabizi to Arabic.workflow` |
| Menu-bar helper app | `~/Applications/Arabizi Hotkey.app` |
| LaunchAgent (starts helper at login) | `~/Library/LaunchAgents/com.arabizi-mac.hotkey.plist` |

For terminal use, make sure `~/.local/bin` is in your `PATH` (for example, in `~/.zshrc`):

```bash
export PATH="$HOME/.local/bin:$PATH"
```

## Testing

Run the local test suite:

```bash
./test.sh
```

- **`./test.sh`**: **25/25** tests pass.
- **Parity with upstream Light mode**: matches the upstream `docs/architecture.md` Light-mode scores:
  - Phrases: **235 / 235**
  - Spellings + exceptions: **2,911 / 2,911**
  - Endings: **42 / 42**
  - Digits & identifiers: **60 / 60**
  - Held-out digit words: **125 / 155**
- **Manual testing**: Quick Action tested in TextEdit; global hotkey (`⌃⌥⌘A`) tested in TextEdit and WhatsApp. Chrome has not been tested yet.

## What's different from the original

### Kept
- The Light-mode Arabizi engine (rules, dictionary search, ranking, digits, recipient endings, particle joining, and Arabic punctuation mapping).
- The same pinned Laren v0.3.5 dictionary and CAMeL DA v1.0 frequency data, fetched with the upstream downloader and verified against the same SHA-256 hashes.
- Personal spelling overrides in `~/.config/arabizi/personal.tsv` (read-only).

### Removed
- Fcitx 5, Wayland, X11, GTK 4, Hyprland, and systemd integration.
- Interactive input method features: live candidate popup, F2 teaching editor, and saving new personal spellings.
- Smart mode (ONNX / CTC transformer) and emoji shortcode mode.

### Mac-specific changes
- CLI tool + macOS Quick Action + `Arabizi Hotkey.app` menu-bar helper instead of a Linux IME.
- Replaced Linux-only syscalls (`/proc/self/exe` → `_NSGetExecutablePath()`, removed `flock()`/`prctl`/`SOCK_SEQPACKET`).
- Added a CMake SDK fallback (`/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk`) for Xcode Command Line Tools setups.
- Added `install.sh` and `uninstall.sh` for user-local installs without `sudo`.

## Troubleshooting

- **Hotkey only beeps:** Toggle **Arabizi Hotkey** off and back on (or remove and re-add it) in **System Settings → Privacy & Security → Accessibility**. Rebuilding or reinstalling re-signs the app ad-hoc, so macOS may require refreshing its Accessibility entry.
- **Quick Action is missing from the menu:** Make sure text is selected first, then quit and reopen the app so macOS picks up the updated Services menu.
- **Menu bar shows `ع!`:** Another app already claimed the `⌃⌥⌘A` shortcut. You can still convert selections from the `ع!` menu bar item.
- **Doesn't appear in WhatsApp's right-click menu:** WhatsApp does not support the macOS Services menu. Use the global hotkey (`⌃⌥⌘A`) instead.

## Uninstall

```bash
./uninstall.sh
```

This removes the CLI binary, runtime data, Quick Action, `Arabizi Hotkey.app`, and its LaunchAgent.

- `~/.config/arabizi/personal.tsv` (if present) is kept untouched.
- The **Arabizi Hotkey** entry in **System Settings → Privacy & Security → Accessibility** must be removed manually if you no longer want it listed.

## License & credits

- Code is licensed under **GPL-3.0-or-later** (see [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md)).
- Dictionary and frequency data carry their own attributions and licenses (see [NOTICE.md](NOTICE.md) and `licenses/`).
- Credits: [salemsayed/omarchy-arabizi](https://github.com/salemsayed/omarchy-arabizi) and [Laren](https://github.com/mmaher88/laren).

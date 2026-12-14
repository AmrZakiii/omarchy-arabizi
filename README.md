<p align="center">
  <img src="docs/media/omarchy-arabizi.png" width="860" alt="Omarchy Arabizi. A blue 3 key becomes an orange ع key above the Nile in Cairo.">
</p>

> 🍎 **On a Mac?** This fork adds a macOS port: a command-line tool, a right-click Quick Action and a global ⌃⌥⌘A hotkey that turns selected Arabizi into Arabic in any app (even WhatsApp). See **[macos-port/](macos-port/)**.


# Omarchy Arabizi

Type Egyptian Arabic in Linux apps with the Latin letters and numbers you already use in chat. Your draft stays in Latin while you choose an Arabic spelling. Press **Space** to insert it.

<p dir="rtl" lang="ar-EG">اكتب فرانكو زي ما بتكتب في الشات. الحروف بتفضل إنجليزي لحد ما تختار الكلمة بالعربي وتدوس مسافة. <a href="docs/arabic.md">دليل التثبيت بالمصري</a></p>

[Install](#install-on-omarchy) · [Screenshots](docs/screenshots.md) · [Teach a spelling](#teach-a-spelling) · [How it works](docs/architecture.md) · [Contribute](CONTRIBUTING.md)

<p align="center">
  <img src="docs/media/typing.gif" width="820" alt="A real GTK text field. Typing 2oleely shows قوليلي. Tab changes the suggestion, the left arrow goes back, and Space accepts it. Typing 7aga completes قوليلي حاجة. Then eb3atlo becomes ابعتله.">
</p>

<p align="center">
  <a href="https://github.com/salemsayed/omarchy-arabizi/releases/latest/download/arabizi-demo.mp4">Download the MP4</a> · <a href="docs/screenshots.md">See light and dark screenshots</a>
</p>

| Type | Get | Meaning |
| --- | --- | --- |
| `2oleely 7aga` | قوليلي حاجة | Tell me something |
| `eb3atlo` | ابعتله | Send it to him |
| `eb3atlha` | ابعتلها | Send it to her |
| `so2al` | سؤال | A question |
| `ezayak ya 7abibi?` | إزيك يا حبيبي؟ | How are you, my dear? |

This is an independent [Laren](https://github.com/mmaher88/laren) fork for **Fcitx 5**. It runs locally in apps with input method support. The default build uses a dictionary and a small trained spelling ranker. An [optional transformer](model/SOURCES.md) runs on CPU. The recording above uses the default build.

## Install on Omarchy

These commands target Arch Linux with Omarchy’s Fcitx service. If you already use Fcitx on another desktop, see [other setups and troubleshooting](docs/setup.md).

[Download the latest release](https://github.com/salemsayed/omarchy-arabizi/releases/latest) and open a terminal in the extracted folder, or clone the project with Git.

```bash
git clone https://github.com/salemsayed/omarchy-arabizi.git
cd omarchy-arabizi
```

**1. Install dependencies** on an up-to-date system.

```bash
sudo pacman -S --needed base-devel cmake ninja gtest python curl \
  fcitx5 fcitx5-gtk fcitx5-qt gtk4 gtk4-layer-shell python-gobject python-cairo noto-fonts
```

**2. Build, test and install** as your regular user. The first build fetches about 47 MiB of public word lists and checks their SHA-256 hashes. Subsequent builds can run offline with `./build.sh`.

```bash
./build.sh --fetch
./setup.py plan
./setup.py install
```

**3. Activate the input method.** Finish any in-progress typing first. Restarting Fcitx briefly interrupts input methods. The enable command adds Egyptian Arabizi to your current input group and preserves the other entries.

```bash
systemctl --user restart omarchy-fcitx5.service
./setup.py enable
```

Press **Super + I** on Omarchy to cycle to **Egyptian Arabizi** (ع). Type `2oleely` and press Space. To try the 27 guided examples, run `xdg-open practice/index.html` with the keyboard enabled.

## While typing

| Key | Action |
| --- | --- |
| Tab or → | Highlight the next suggestion |
| Shift + Tab or ← | Go back |
| Space | Accept the word and add a space |
| Enter | Accept without a space |
| Shift + Space | Keep the Latin spelling |
| Esc | Discard the draft |
| F2 or the **+** in the row | Edit or teach a spelling |

Digits stay available for Arabizi sounds. For example, `2` can represent the ق in `2oleely` or the hamza in `so2al`. Both the number row and numeric keypad work. Ordinary input like `12:30` and `USB3` stays intact. Some Wayland terminals show your draft in the suggestion row.

## Teach a spelling

Even if the right choice is missing, you can add it without an Arabic keyboard.

1. Type `zizoosh` and press **F2** before Space.
2. Type `zyzwsh` in the spelling editor to make **زيزوش**. You can also click letters or paste Arabic.
3. Press **Enter** to save and insert. Next time, `zizoosh` brings up your spelling first.

**Shift + Enter** inserts once. **Ctrl + Delete** forgets a saved choice. **Esc** returns to your draft.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="practice/preview/editor-dark.png">
  <img src="practice/preview/editor-light.png" width="570" alt="The spelling editor shows suggestions and an Arabic keyboard with Latin hints on each key.">
</picture>

<details>
<summary>Manage saved spellings from the terminal</summary>

```bash
./tools/prefer.py eb3atlo ابعتله
./tools/prefer.py meeting =
./tools/prefer.py --forget meeting
```

The equals sign tells Arabizi to leave a particular word in Latin.

</details>

## Privacy and removal

Typing works offline. The addon keeps no typing history. Only spellings you explicitly save go into `~/.config/fcitx5/arabizi/personal.tsv` by default. The editor reads the clipboard only when you request Paste. Applications control whether a field is marked sensitive.

If you selected an Arabizi theme, switch back to your previous theme first. Run these commands from the project folder.

```bash
./setup.py disable
./setup.py uninstall
systemctl --user restart omarchy-fcitx5.service
```

Saved spellings remain yours. The installer checks for local edits and removes only files it manages.

## Credits and license

Built on [Laren 0.3.5](https://github.com/mmaher88/laren/tree/v0.3.5), [Mohamed Hossam’s Egyptian spelling data](https://github.com/BackendNeuron/egyptian-arabizi-franco) and [CAMeL Arabic Frequency Lists](https://github.com/CAMeL-Lab/Camel_Arabic_Frequency_Lists).

Code is [GPL-3.0-or-later](LICENSE). The data and theme have separate [credits and licenses](NOTICE.md). Read [the evaluation](docs/architecture.md#evaluation) for measured results, limitations and reproducible tests. Contributors can start with [CONTRIBUTING.md](CONTRIBUTING.md) or [AGENTS.md](AGENTS.md).

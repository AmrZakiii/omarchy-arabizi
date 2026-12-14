# Installation notes

[Quick start](../README.md#install-on-omarchy) · [بالمصري](arabic.md) · [Optional model](../model/SOURCES.md)

## What changes

Use the [quick start](../README.md) from the project root. Only the package manager needs elevated privileges. The build writes to `build/`. The installer does not edit Hyprland, systemd units, Omarchy templates, Fcitx hotkeys or the selected theme.

| Command | Effect |
| --- | --- |
| `./setup.py plan` | Lists the files the staged build would add, replace or remove. |
| `./setup.py install` | Installs the staged light or smart profile for the current user. |
| `./setup.py check` | Compares the installed files with the installation record. Works after the build folder has been deleted. |
| `./setup.py enable` | Asks the running Fcitx instance to add `arabizi` to its current group. Existing layouts and group order are preserved. |
| `./setup.py disable` | Removes `arabizi` from the current group. Keep another input method in the group. |
| `./setup.py uninstall` | Removes managed files after checking for local changes. Leaves your spelling file and other input methods alone. |

Default paths follow the current user’s home directory. The installer uses absolute XDG data and state directories when set.

| Location | Contents |
| --- | --- |
| `~/.local/lib/fcitx5/arabizi.so` | Fcitx addon. Its absolute path is written into the user’s addon registration. |
| `~/.local/share/fcitx5/` | `addon/arabizi.conf`, `inputmethod/arabizi.conf`, `arabizi/` data and two optional themes. |
| `~/.local/share/licenses/omarchy-arabizi/` | Notices for the code, theme and data. |
| `~/.local/share/icons/hicolor/scalable/apps/` | The `fcitx-arabizi.svg` icon. |
| `~/.local/state/omarchy-arabizi/install.json` | Managed paths and checksums. |
| `~/.config/fcitx5/arabizi/personal.tsv` | Your explicit saved spellings. The addon creates this private file on the first save. |

An existing Laren installation has its own ID, data and preferences. You can leave it installed. A separate `arabizi/user_dictionary.tsv` in the Fcitx data directory is optional. When present, it selects the text dictionary path in place of the compiled frequency index.

## Other Fcitx desktops

The core needs Linux, Fcitx 5.1.13 or newer, a C++20 compiler, CMake 3.21+, Ninja, pkg-config, Python 3.11+, Bash, util-linux and GLib. The tests use GoogleTest, libxkbcommon headers and Fcitx5GClient (part of `fcitx5-gtk` on Arch). The Fcitx test frontend is used when installed. `curl` is needed for fetching. The optional floating F2 palette uses the system Python, GTK 4, PyGObject, Cairo and gtk4-layer-shell on a supported Wayland compositor. The inline editor stays available without it.

1. Make sure Fcitx 5 is the desktop’s active input method framework and your apps have the necessary GTK or Qt integration.
2. Build and install as in the [README](../README.md). Use your desktop's normal way of restarting Fcitx, or log out and back in.
3. Run `./setup.py enable` on the desktop session bus. Alternatively open `fcitx5-configtool`, uncheck **Only Show Current Language**, add **Egyptian Arabizi**, then apply. The GUI is optional and comes from the `fcitx5-configtool` package on Arch.
4. Use your configured Fcitx switch shortcut. On Omarchy 4.6 the desktop defaults are **Super + I** and **Super + Shift + I**. Other desktops may bind different keys.

The command-line group manager uses `busctl --user` and `fcitx5-remote`. It changes the current group only. If you use multiple groups, enable or disable Arabizi in each intended group. The tests use a disposable Alt + Shift binding, which is never installed.

## Make the popup look like the demo

The short horizontal suggestion row comes from the engine. Fcitx and the client theme determine its final appearance. The demo uses the **Arabizi Light** theme with large text for recording.

* In `fcitx5-configtool`, open **Addons → Classic User Interface → Configure**. Enable advanced options if necessary.
* Choose **Arabizi Light** for Theme and **Arabizi Dark** for Dark Theme. Try **Noto Sans Arabic UI Medium 14** for everyday use. The recording uses size 21.
* These are Fcitx-wide settings. If an application draws its own popup, its styling can differ. The F2 palette reads the current Omarchy colors when available.

## Updates and offline builds

Run `./build.sh` then `./setup.py plan` and `./setup.py install` to update. Restart Fcitx after installation. Repeat `--smart` on each build if you want to keep that profile. A plain build stages light mode.

For an offline first build, copy the two unmodified archives into `build/cache/` before running `./build.sh`. They are available from [Laren v0.3.5](https://codeload.github.com/mmaher88/laren/tar.gz/refs/tags/v0.3.5) and [CAMeL DA v1.0](https://github.com/CAMeL-Lab/Camel_Arabic_Frequency_Lists/releases/download/v1.0/DA_freq_lists.tsv.zip).

```text
build/cache/laren-0.3.5.tar.gz
build/cache/DA_freq_lists.tsv.zip
```

The expected checksums are in [tools/data.py](../tools/data.py). A failed download leaves the previous stage intact. If a checksum differs, check the source revision and file contents before retrying. Never disable the check to work around a changed artifact.

## Troubleshooting

| Symptom | First checks |
| --- | --- |
| The command cannot reach Fcitx | Run `fcitx5-remote --check -q` inside your graphical session. On Omarchy inspect `systemctl --user status omarchy-fcitx5.service`. A service that was intentionally disabled needs your normal desktop setup first. |
| Egyptian Arabizi is missing | Run `./setup.py check` and restart Fcitx after installing. Check the active group. User-local and system packages for the same `arabizi` ID should not be mixed. |
| A field keeps English text | Confirm `fcitx5-remote -n` reports `arabizi` with the input method active. Restart the affected app after enabling Fcitx. Password, email, URL and numeric fields are deliberately skipped when the app flags them. |
| The preview appears below the text | Wayland terminals can put the whole draft in the suggestion row. In other apps inline composition depends on client support. |
| F2 does not show a floating keyboard | Try it on an unsent word containing a Latin letter. On X11 or a compositor without layer shell use the inline editor. Check the GTK dependencies for the floating version. |
| Install refuses to replace a file | Back up the reported file and resolve the conflict. A hand-edited file or another installation is never silently overwritten. |

To uninstall, follow [the removal steps](../README.md#privacy-and-removal). Select your previous theme first. You can keep your saved spellings for a later installation.

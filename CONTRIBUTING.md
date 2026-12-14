# Contributing

A good report can be as small as a word. Give us the Latin input, the first suggestion, the spelling you wanted and, if it helps, a short invented phrase. English meanings are useful too. Keep private conversations and personal dictionaries out of reports.

For input problems, include the desktop, app, Wayland or X11, Fcitx version, light or smart build, and whether you used the number row or the keypad. For example, `2oleely` should give `قوليلي` and `12:30` should stay unchanged.

## Local development

Use the [build dependencies](README.md#install-on-omarchy). The following commands stage and test the keyboard without installing it into your desktop.

```bash
./build.sh --fetch
./tools/test.sh
```

No further network access is needed for a light rebuild. `JOBS=2 ./build.sh` limits concurrent compiler jobs. Builds use `build/cmake/`, the verified archives live in `build/cache/` and the disposable installation is in `build/home/`. Rebuild when the source directory moves. CMake caches absolute paths.

For end-to-end testing on Arch, add the following packages as needed.

```bash
sudo pacman -S --needed sway foot wtype jq pyside6 xorg-server-xvfb xorg-xauth xdotool
./tools/test.sh --desktop
```

The tests isolate D-Bus, HOME and the display. Run on a Linux machine that permits local Unix sockets. They do not need a running Omarchy session. The X11 check uses Xvfb. Nothing gets typed into your active app.

| Check | Command |
| --- | --- |
| Installer conflicts and rollback, no bus needed | `python3 tests/test_install.py` |
| Real user-local installation and input group round trip | `tests/install.sh` |
| Light spelling, keyboard and F2 checks | `python3 tests/check.py --light` |
| Staged spelling checks | `python3 tests/check.py` |
| Keypad agreement and profile differences | `python3 tests/compare.py --diff` |
| Terminal typing and saved spelling | `tests/wayland.sh` |
| GTK 4 and Qt 6 on both display protocols | `tests/toolkits.sh` |
| Refit with `python-numpy` | `./training/rebuild.sh` |
| Optional worker and fallback, after a smart build | `python3 tests/test_worker.py` and `python3 tests/profiles.py` |
| Actual five-minute idle exit and restart | `python3 tests/profiles.py --idle` |

## Making a change

1. Add a regression near the behavior you want to change. Preserve a counterexample too. A new final `-an` rule, for instance, should improve `ta2reban` while protecting `kaman`.
2. Keep the change small. Engine code lives in `src/`, menus and keystrokes in `src/engine/`, the Wayland spelling palette in `ui/` and builtin spelling pairs in `data/`. Use UTF-8 and a single tab between spelling and result. `=` means keep Latin.
3. Keep the evaluation independent of fitting. See [how to regenerate weights](docs/architecture.md#reproduce-the-ranking-weights). Keep a note of any newly missed words, even if the overall total improves.
4. Run the relevant checks and describe the results. For C++ use the project `.clang-format` on changed code. For Python use `ruff format --check .` and `ruff check .`. Check shell scripts with ShellCheck and review the staged diff.

## Practice and media

`practice/index.html` works directly from disk. With Playwright and its headless Chromium installed, `node tests/practice.cjs` exercises both palettes and all 27 targets at two widths.

To regenerate the demo from a staged build, install `sway`, `wtype`, `jq`, `grim`, `ffmpeg`, `adwaita-fonts` and the GTK dependencies, then run `KEEP_FRAMES=1 ./tools/demo.sh`. The script types into a dedicated GTK window, checks the committed text and records the real candidate row on a headless display. It uses light mode even when smart is staged. Inspect the GIF and individual frames in `build/frames.*` before including a media change. The MP4 goes to `dist/` for sharing separately.

## Upstream and release review

This is a standalone derivative of [Laren 0.3.5](https://github.com/mmaher88/laren/tree/v0.3.5). For an upstream Laren proposal, reproduce the issue on the target revision first. Separate generic engine or input fixes, focused tests, Egyptian data and Omarchy-specific packaging into reviewable changes. Keep distribution-specific setup here unless the receiving project wants it. No changes to Omarchy core are required to use this addon.

Keep third-party notices intact and include sources and redistribution terms for new data. See [NOTICE.md](NOTICE.md). Contributions to the code are under GPL-3.0-or-later.

Package a reviewed commit with `./tools/source.sh`. For a reviewed index before the first commit, use `./tools/source.sh --staged`. The command builds a source-only tarball and checksum from the Git tree. Set `SOURCE_DATE_EPOCH` for repeatable timestamps. Extract it into a new directory, verify the checksum, rebuild and test before publishing.

For maintainers who want a system package, [the packaging notes](packaging/README.md) cover CMake staging. The installer and release helper never publish anything.

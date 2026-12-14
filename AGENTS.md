# Working on Omarchy Arabizi

These instructions apply throughout this repository. The target is an Egyptian Arabizi input method for Fcitx 5. People type Latin letters and digits, see a Latin draft and choose an Arabic word. Read [README.md](README.md) and [the pipeline](docs/architecture.md) first.

## First run

Run commands from the repository root as a regular user. Inspect `git status --short` and keep existing user edits. Use `./build.sh` when the two verified archives are cached. On a first build with network access, `./build.sh --fetch` fetches the public dictionary inputs. If network access is unavailable, [the setup guide](docs/setup.md#updates-and-offline-builds) lists their expected locations.

```bash
./build.sh --fetch
./tools/test.sh
```

For a user who asks to install, check `./setup.py plan`, explain which group and desktop service apply, then follow the [user installation](README.md#install-on-omarchy). Ordinary development and tests need no live installation. Do not rewrite another input method, the user’s Fcitx profile, Hyprland configuration, systemd units or stock Omarchy files.

## Edit the right layer

| Change | Main files | What to verify |
| --- | --- | --- |
| Digits, vowels, spelling costs | `src/core/rule_engine.*`, `search.cpp`, `digits.cpp`, `training/fit.py` | Keep training alignment and runtime rules consistent. Cover positive and negative examples. |
| Egyptian words and suffixes | `data/*.tsv`, `src/core/endings.cpp`, `src/engine/laren_engine.cpp` | Check the whole family of spellings. Preserve the literal choice, saved choices and alternatives. |
| Keystrokes and popup | `src/engine/laren_state.cpp`, `theme/` | Keep the draft Latin, keep the highlighted Arabic separate, and preserve ordinary numbers, navigation and shortcuts. |
| Personal spellings | `src/engine/teaching.cpp`, `src/core/personal.cpp`, `src/core/spelling.cpp`, `ui/editor.py`, `tools/prefer.py` | F2 must allow a word missing from the list. Save explicitly, support insert once and forget, and preserve private file permissions and atomic updates. |
| Optional inference | `src/engine/predictor.cpp`, `model/` | Preserve cold-start, timeout, stale-reply and missing-model fallback. Light mode must remain useful by itself. |
| Installation | `CMakeLists.txt`, `src/CMakeLists.txt`, `setup.py` | Update both the staged files and the installer allowlist. Test install, reinstall, rollback and removal. |
| Docs and recordings | `practice/index.html`, `tools/demo/`, `docs/` | Keep English and Egyptian Arabic instructions aligned with tested behavior. Use real UI for captures. |

The names `laren` and `LarenState` in C++ trace back to the upstream project. The public input method, addon and data ID are `arabizi`. Keep those IDs consistent across manifests, fixtures and code.

## What to run

* `./build.sh` compiles, verifies the dictionary, runs CTest and stages a clean temporary home. See `build/tests.log` on failure.
* `./tools/test.sh` runs installer tests, private D-Bus checks, spelling fixtures and keypad comparisons against the staged build. Use `./tools/test.sh --desktop` after any user-visible typing or editor change. [The contributor guide](CONTRIBUTING.md) lists dependencies.
* After changing rules or seed data, run `./training/rebuild.sh`. Review `build/training/phone_weights.h` against `src/core/phone_weights.h`. Copy the generated file only if the changes are intentional. Rebuild, reproduce the fit again and compare both accuracy and new failures. Never edit generated weights by hand.
* Use `./build.sh --smart` with a verified local model cache for model work. Read [model/SOURCES.md](model/SOURCES.md) before opting into its separate fetch. Run `python3 tests/profiles.py --idle` for lifecycle changes.
* For page changes, run `node tests/practice.cjs` with Playwright Chromium available. For demo changes run `KEEP_FRAMES=1 ./tools/demo.sh` and inspect the actual output. The GIF is tracked. The MP4 stays in `dist/`.
* Finish with `git diff --check` and `git diff --cached --check`. State which tests ran, any omissions and changes in both first-choice scores. Do not claim a general accuracy percentage from these fixtures.

## Privacy and releases

* Work only with synthetic input and public examples. Never inspect, copy or commit a real `personal.tsv`, typing history, private messages, clipboard content or a live desktop screenshot. Test scripts create their own HOME and session bus. Keep the display and focus guards intact.
* Do not send input to a network service. The runtime is local. Respect application capability flags for password, sensitive, numeric, URL and email fields. Ordinary selection must never save words.
* Keep the 155 held-out inputs disjoint from the training labels. Fix the underlying rule before adding an exception. Do not move failures into a training list or weaken checks to make a score rise.
* Keep `build/`, `dist/`, large dictionaries, binaries, caches, model assets and generated vocabularies out of Git. Preserve [upstream notices](NOTICE.md) and document changes to source pins, licensing or formats.
* Use `./tools/source.sh` on a reviewed commit, or `./tools/source.sh --staged` for an explicitly reviewed index. Verify the archive from an empty directory before distribution. Do not upload packages, create a remote, push or open a pull request unless the user asks.

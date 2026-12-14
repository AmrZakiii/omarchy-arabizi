> **macOS port note:** this folder (`macos-port/`) is a macOS port of Omarchy Arabizi. It reuses the Light-mode engine and data; the Fcitx/GTK/Wayland parts, the Smart (ONNX) mode, the project illustration and the GTK demo mentioned below are not included here. The notice below is kept unchanged from upstream.

# Origins and redistribution

Omarchy Arabizi is an independent derivative of [Laren 0.3.5](https://github.com/mmaher88/laren/tree/v0.3.5) by the Laren contributors. It is a community project. The Omarchy, Fcitx and Laren projects do not maintain this distribution.

The source code is distributed under [GPL-3.0-or-later](LICENSE). The archive includes the editable C++ sources, tests, build scripts, ranking trainer, user interface and documentation. The project illustration was created with OpenAI image generation for this project. The demo uses a synthetic GTK field on a private display. The source license also covers the project’s original contributions to the artwork and documentation, to the extent rights apply.

## Changes made on 14 December 2026

* Kept Laren’s core transliteration, dictionary, emoji support and tests. Registered a separate `arabizi` Fcitx addon and input method.
* Added compact lookup tables, Egyptian spelling data, number handling, ending rules, learned ranking, optional inference, Latin composition and explicit spelling preferences. Removed the typing-history implementation.
* Reworked the build and installation for user-local and staged installs. Added tests, practice materials, media and two optional Classic UI themes.

## Data and other components

| Component | Origin and terms |
| --- | --- |
| `data/arabizi.tsv` | Derived in part from the [Egyptian Arabizi Franco seed](https://github.com/BackendNeuron/egyptian-arabizi-franco/tree/a281d4d7422fa6464f5042300249de12355c45aa/data/seed) by Mohamed Hossam. Aligned words, corrected spellings and added variants. See the [MIT notice](licenses/EGYPTIAN-LICENSE). |
| `data/egyptian.tsv` | Project additions and Latin exceptions. The personal spelling file is separate and excluded. |
| `theme/theme.conf.in` | Adapted from [Omarchy’s Fcitx theme](https://github.com/omacom/omarchy/blob/master/default/themed/fcitx5-theme.conf.tpl). See the [MIT notice](licenses/OMARCHY-LICENSE). The panel artwork is specific to this project. |
| `dictionary.tsv` and `dictionary.tsv.idx` | Downloaded at build time from Laren. The packed version is a transformation of the same word list. The [dictionary attribution](licenses/DICTIONARY-LICENSE) covers CAMeL MIX, FrequencyWords and Wikipedia sources. Both data files carry [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). |
| `dictionary.tsv.idx.da` | Derived locally from [CAMeL Arabic Frequency Lists, DA v1.0](https://github.com/CAMeL-Lab/Camel_Arabic_Frequency_Lists/releases/tag/v1.0). The [dialect notice](licenses/DIALECT-LICENSE) describes the alignment and compression. The resulting counts carry [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). |
| `emoji.tsv` | Read unchanged from the pinned Laren release. |
| `src/core/phone_weights.h` | Small numerical ranking parameters fitted from the two published spelling lists and candidate frequencies in the above sources. See [the reproduction steps](docs/architecture.md). |
| Optional smart profile | [Aser01’s Egyptian model and the ONNX Runtime](model/SOURCES.md) are separate downloads. The source release contains neither those files nor a compiled helper. The ONNX Runtime notices apply to the runtime only. |

The relative license links above refer to the source tree. Installed copies of the notices are placed together under `share/licenses/omarchy-arabizi/`. Keep these notices with derived packages. The separate terms for the dictionary and frequency data apply when distributing the compiled tables.

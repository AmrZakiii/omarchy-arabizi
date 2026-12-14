# How the keyboard chooses a word

[Back to the README](../README.md) · [Data sources](../NOTICE.md) · [Training](#reproduce-the-ranking-weights)

## The two profiles

**Light** uses a C++ transliterator plus a small, locally fitted statistical ranker. **Smart** also asks a separately downloaded, pretrained Egyptian transformer for a suggestion when a word is ambiguous. Neither profile uses a chat service. The engine handles the current word and does not send sentences, window titles or surrounding text to the model.

For example, `2oleely` used to suggest `أليلي`. The number `2` can represent a glottal stop written as ق in Egyptian Arabic, as well as several hamza forms. The engine searches those alternatives in a dictionary. Word frequencies, vowel position, spelling costs and repeated-letter rules help select **قوليلي**. The light profile already handles this example.

## From keystroke to commit

1. **Compose.** [LarenState](../src/engine/laren_state.cpp) holds a Latin draft per input context. The digit row and printable numeric keypad keys share the same logic. App shortcuts and flagged sensitive fields bypass conversion. Pure numbers and common identifiers have literal paths.
2. **Prefer explicit choices.** Saved spellings win. The two public spelling lists supply common words and Latin exceptions. The engine handles unique variants, prefixes and a bounded family of Egyptian recipient endings such as `eb3atlo` and `eb3atlha`. The raw spelling remains selectable.
3. **Search the dictionary.** [RuleEngine](../src/core/search.cpp) keeps viable prefixes in a trie. Each prefix retains its cheapest alignment. The search considers up to 160 prefixes per input position. `2` and modified digits can have alternate readings. Final `an` can represent the ا of `تقريبا` while a literal ن remains possible in `كمان`.
4. **Score.** A regularized conditional logit combines position-specific Latin-to-Arabic mapping costs, word length, word frequency and dialect counts. The trained parameters are small enough to embed in [a C++ header](../src/core/phone_weights.h). A dictionary miss can still yield a phonetic guess.
5. **Optionally consult the model.** [Predictor](../src/engine/predictor.cpp) asks a separate process for a single spelling. Only ambiguous, weak or digit-bearing candidates without a saved preference qualify. The engine checks digit order, word length and compatibility. A guess can move to the front, stay as an alternative or be rejected.
6. **Choose.** Tab and the arrows move the selection. Space or Enter commits. The engine keeps the draft in Latin until a commit, including when you browse alternatives. A few prefixes such as `el` attach to the following word. Wayland terminals have a compact preview path to avoid cursor-position races.

The [F2 editor](../src/engine/teaching.cpp) works even when no proposed word is correct. The optional [GTK palette](../ui/editor.py) talks to the engine over a private socket. The engine owns the draft and dismisses the palette on a focus or capability change. Explicit saves use a directory lock, a private temporary file and atomic replacement. The CLI uses the same file format and locking convention.

## What is downloaded

[tools/data.py](../tools/data.py) verifies both source archives and reads only the required members. The dictionary contains 1,554,891 words. The build checks every compiled entry. It aligns 989,430 CAMeL dialect matches to trie nodes in a compact side table. CAMeL DA covers several dialects. The Egyptian bias comes partly from the project spelling lists and training examples.

The compiled index is optional at runtime. An older, corrupt or missing index triggers the text dictionary path. The dialect side table is used only with a compatible packed index.

The [optional model](../model/SOURCES.md) is an independent quantized CTC transformer. The worker loads asynchronously, uses one CPU thread and waits on a local socket. Each suggestion has a 12 ms polling budget. A late answer is discarded before reuse. The worker exits after five idle minutes. Only the light path is needed for typing.

## Reproduce the ranking weights

After building, install NumPy (`python-numpy` on Arch) and run the following.

```bash
./training/rebuild.sh
```

The [exporter](../training/export.cpp) uses the engine’s rule table and trie to construct competing spellings. The [fitter](../training/fit.py) aligns them and fits a full-batch model with fixed initial parameters. This revision uses **2,171 contrast sets and 23,250 candidate rows**. Only the two project spelling tables provide labels. The personal file, application input and test fixtures never enter the training command.

The script writes `build/training/phone_weights.h` and compares it byte for byte with the checked-in header. If a deliberate change affects the weights, review the generated diff, update the header, rebuild, retrain and rerun the tests. Small numerical differences across CPU or NumPy versions are possible. Report them with the toolchain details.

## Evaluation

These are exact first-choice matches on a clean profile, with no personal spellings. The fixed regression sets measure known behavior. The 155-word set is held out from the local fit and contains difficult number spellings. It has been used to evaluate changes. The training contents of the external transformer are outside this project’s control.

| Input set | Light | Smart |
| --- | ---: | ---: |
| Phrases | 235 / 235 | 235 / 235 |
| Project spellings and literal exceptions | 2,911 / 2,911 | 2,911 / 2,911 |
| Egyptian recipient endings | 42 / 42 | 42 / 42 |
| Digits, keypad and identifiers | 60 / 60 | 60 / 60 |
| Practice targets | 27 / 27 | 27 / 27 |
| Held-out digit spellings | 125 / 155 | 131 / 155 |
| External Egyptian sample | 29 / 49 | 29 / 49 |

The two profiles sometimes disagree even when the totals match. Multiple Egyptian spellings can be reasonable. For example, `3ezoma` is **عزومة** in the intended example, and light can give **عظمة**. A correct alternative below the first suggestion still counts as a miss. Smart results can vary under CPU load because late replies fall back to light.

```bash
python3 tests/check.py --light
python3 tests/check.py
python3 tests/compare.py --diff
```

Build with `--smart` first to compare both. For the optional external check, obtain `dev.json` and `test.json` from the [pinned ArabiziKit corpus](https://huggingface.co/datasets/rabeeeehh/arabizi-kit-corpus/tree/11d51d185cc1dd0f24b43eadff1c8df54291cf04) under its own terms. Put the files in `build/arabizikit/` and run `python3 tests/compare.py --kit build/arabizikit`. The script checks their hashes, selects Egyptian rows with equal word counts, aligns words by position, filters project examples and retains unambiguous labels. This small selection can include alignment errors and is not a general accuracy estimate.

The comparison repeats every input on the number row and on the numeric keypad with two modifier states. The test fails on any disagreement.

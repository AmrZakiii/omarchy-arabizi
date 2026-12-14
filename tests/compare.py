#!/usr/bin/env python3
"""Compare first choices on the number row and keypad in disposable Fcitx sessions."""

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import tempfile
from collections import defaultdict
from pathlib import Path

from check import project, read_pairs, tests

# Optional, manually downloaded ArabiziKit files. No network access or personal text.
# https://huggingface.co/datasets/rabeeeehh/arabizi-kit-corpus/tree/11d51d185cc1dd0f24b43eadff1c8df54291cf04
SPLITS = {
    "test": "57ff73c503fd040df3a92698d818a04b6c700798bad9817153d6c0cfdb77eae9",
    "dev": "ea271645b6e47e0cb2e6db1ffef85bec8d1e11b4c45b6fda9beb7544b53a421b",
}


def external(directory):
    avoid = {
        key
        for path in (
            project / "data/arabizi.tsv",
            project / "data/egyptian.tsv",
            tests / "fixtures/recipients.tsv",
            tests / "fixtures/phrases.tsv",
        )
        for token in read_pairs(path.read_text())
        for key in token.split()
    }
    aligned = defaultdict(set)
    for split, sha in SPLITS.items():
        data = (directory / (split + ".json")).read_bytes()
        if hashlib.sha256(data).hexdigest() != sha:
            raise ValueError(f"Expected the pinned ArabiziKit {split} split")
        for row in json.loads(data)["entries"]:
            latin = row["arabizi"].lower().split()
            arabic = row["reference"].split()
            if row["dialect"] != "egyptian" or len(latin) != len(arabic):
                continue
            for a, b in zip(latin, arabic):
                a, b = a.strip(".,?!-;"), b.strip(".,?!؟،؛-;")
                if (
                    a not in avoid
                    and re.fullmatch("[a-z2-9']{3,20}", a)
                    and re.search("[a-z]", a)
                    and re.fullmatch("[ء-غف-ي]+", b)
                ):
                    aligned[a].add(b)
    words = {a: next(iter(labels)) for a, labels in aligned.items() if len(labels) == 1}
    assert len(words) == 49
    return words


def evaluate(profile, groups):
    with tempfile.TemporaryDirectory(prefix="arabizi-compare-") as tmp:
        lab = Path(tmp)
        home = lab / "home"
        shutil.copytree(project / "build/home", home)
        if profile != "smart" and (home / ".local/share/fcitx5/arabizi/egyptian-ctc").is_dir():
            shutil.rmtree(home / ".local/share/fcitx5/arabizi/egyptian-ctc")
        for filename in ("config", "profile"):
            shutil.copy2(tests / "fixtures" / filename, home / ".config/fcitx5" / filename)
        shutil.copy2(project / "build/cmake/tests/probe", lab / "probe")
        keys = dict.fromkeys(k for group in groups.values() for k in group)
        env = dict(
            PATH="/usr/bin:/bin",
            HOME=str(home),
            LANG="C.UTF-8",
            ARABIZI_COMPARE="1",
            XDG_RUNTIME_DIR=tmp,
            ARABIZI_LAB=tmp,
            USER=os.environ.get("USER", "test"),
            FCITX_ADDON_DIRS=f"/usr/lib/fcitx5:{home}/.local/lib/fcitx5",
        )
        proc = subprocess.run(
            ["dbus-run-session", "--", "bash", tests / "session.sh"],
            cwd=project,
            env=env,
            text=True,
            input="".join(k + "\n" for k in keys),
            capture_output=True,
            timeout=180,
        )
        if proc.returncode:
            raise RuntimeError(proc.stderr[-1000:])
        out = {k: choices for k, *choices in (s.split("\t") for s in proc.stdout.splitlines())}
        assert keys.keys() == out.keys() and all(len(opts) == 3 for opts in out.values())
        for name, group in groups.items():
            correct = sum(out[key][0] == truth for key, truth in group.items())
            diff = sum(len(set(out[key])) != 1 for key in group)
            print(
                f"{profile:6} {name:16} {correct:3} / {len(group)} exact, "
                f"{diff} keypad disagreements",
                flush=True,
            )
            if diff:
                raise AssertionError(f"Keypad behavior differs for {name}")
            if name == "Digits" and correct != len(group):
                raise AssertionError("Unexpected number handling")
        return {key: options[0] for key, options in out.items()}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--kit", type=Path, help="folder with pinned test.json and dev.json")
    parser.add_argument(
        "--diff", action="store_true", help="show differing predictions for the public fixtures"
    )
    args = parser.parse_args()
    groups = {
        "Digits": read_pairs((tests / "fixtures/digits.tsv").read_text()),
        "Held out": read_pairs((tests / "fixtures/heldout.tsv").read_text()),
    }
    if args.kit:
        groups["ArabiziKit"] = external(args.kit)
    profiles = ["light"]
    if (project / "build/home/.local/share/fcitx5/arabizi/egyptian-ctc/arabizi-ctc").is_file():
        profiles.append("smart")
    predictions = {p: evaluate(p, groups) for p in profiles}
    if args.diff and "smart" in predictions:
        for word, light in predictions["light"].items():
            smart = predictions["smart"][word]
            if smart != light:
                print(f"{word}   {light}  →  {smart}")

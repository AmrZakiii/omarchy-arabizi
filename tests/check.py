#!/usr/bin/env python3
"""Offline first-choice checks on a disposable Fcitx session. Takes no user input."""

import argparse
import json
import os
import re
import shutil
import subprocess
import tempfile
from collections import defaultdict
from pathlib import Path

project = Path(__file__).resolve().parents[1]
tests = project / "tests"


def read_pairs(data):
    return dict(
        line.split("\t", 1)
        for line in data.splitlines()
        if line.strip() and not line.startswith("#")
    )


def variants(entries):
    # Synthetic stress test. Some mechanical q/2 replacements are inappropriate
    # when a 2 represents hamza, so report these separately from the phrases.
    alts = defaultdict(set)
    substitutions = [
        ("5", "kh"),
        ("kh", "5"),
        ("3'", "gh"),
        ("gh", "8"),
        ("8", "gh"),
        ("gh", "3'"),
        ("7", "h"),
        ("y$", "i"),
        ("i$", "y"),
        ("oo", "ou"),
        ("ee", "ii"),
        ("ou", "oo"),
        ("^el", "al"),
        ("q", "2"),
        ("2", "q"),
    ]
    for token, word in entries.items():
        if len(token) < 4 or not re.fullmatch("[a-z2-9']+", token):
            continue
        for lhs, rhs in substitutions:
            alt = re.sub(lhs, rhs, token)
            if alt not in entries:
                alts[alt].add(word)
        if token[-1].isalpha():
            alt = token + token[-1] * 3
            if alt not in entries:
                alts[alt].add(word)
    return {key: next(iter(words)) for key, words in alts.items() if len(words) == 1}


def check(light=False):
    phrases = read_pairs((tests / "fixtures/phrases.tsv").read_text())
    exact = read_pairs((project / "data/arabizi.tsv").read_text())
    extra = read_pairs((project / "data/egyptian.tsv").read_text())
    extra = {k: k if v == "=" else v for k, v in extra.items()}
    groups = {
        "Phrases": phrases,
        "Original spellings": exact,
        "Additional spellings": extra,
        "Egyptian endings": read_pairs((tests / "fixtures/recipients.tsv").read_text()),
        "Arabizi digits": read_pairs((tests / "fixtures/digits.tsv").read_text()),
        "Synthetic variants": variants(exact),
        "Held-out digit words": read_pairs((tests / "fixtures/heldout.tsv").read_text()),
    }
    if set(exact) & set(extra) or set(groups["Held-out digit words"]) & (
        exact.keys() | extra.keys()
    ):
        raise RuntimeError("The public spelling lists and held-out inputs must be disjoint")
    page = (project / "practice/index.html").read_text()
    practice = json.JSONDecoder().raw_decode(page.split("const examples = ", 1)[1])[0]
    for name, samples in practice.items():
        assert all(len(row) == 3 and all(row) for row in samples)
        groups["Practice " + name] = {latin: arabic for latin, arabic, _ in samples}
    with tempfile.TemporaryDirectory(prefix="arabizi-check-") as tmp:
        path = Path(tmp)
        home = path / "home"
        shutil.copytree(project / "build/home", home, copy_function=shutil.copy2)
        if light and (home / ".local/share/fcitx5/arabizi/egyptian-ctc").is_dir():
            shutil.rmtree(home / ".local/share/fcitx5/arabizi/egyptian-ctc")
        for name in ["config", "profile"]:
            shutil.copy2(tests / "fixtures" / name, home / ".config/fcitx5" / name)
        shutil.copy2(project / "build/cmake/tests/probe", path / "probe")
        env = dict(
            PATH="/usr/bin:/bin",
            HOME=str(home),
            LANG="C.UTF-8",
            XDG_RUNTIME_DIR=tmp,
            ARABIZI_LAB=tmp,
            USER=os.environ.get("USER", "test"),
            FCITX_ADDON_DIRS=f"/usr/lib/fcitx5:{home}/.local/lib/fcitx5",
        )
        data = "".join(k + "\n" for group in groups.values() for k in group)
        session = subprocess.run(
            ["dbus-run-session", "--", "bash", tests / "session.sh"],
            env=env,
            cwd=project,
            text=True,
            input=data,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            timeout=300,
        )
        if session.returncode:
            raise RuntimeError(session.stderr[-1000:])
        for line in session.stderr.splitlines():
            if line.startswith(
                (
                    "VmRSS:",
                    "cold start",
                    "Number row",
                    "Editor tests",
                    "Active model probe",
                    "Personal file",
                )
            ) or re.match(r"^\d+ keys", line):
                print(line)
        got = read_pairs(session.stdout)
        for label, group in groups.items():
            wrong = [k for k, expected in group.items() if got[k] != expected]
            print(label, len(group) - len(wrong), "/", len(group))
            if label == "Phrases":
                for k in wrong[:10]:
                    print(" ", k, "→", got[k], "  expected", group[k])
                if wrong:
                    raise RuntimeError("Phrase regression")
            elif label == "Held-out digit words":
                if len(group) - len(wrong) < 125:
                    raise RuntimeError("Held-out score fell below the light profile baseline")
            elif label != "Synthetic variants" and wrong:
                raise RuntimeError(
                    f"Spelling regression: {[(k, got[k], group[k]) for k in wrong[:5]]}"
                )
        assert not list(home.rglob("word_history*")), "Unexpected typed history"


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--light", action="store_true", help="run without the optional transformer")
    check(parser.parse_args().light)

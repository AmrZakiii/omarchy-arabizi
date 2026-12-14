#!/usr/bin/env python3
"""Manage one explicit Arabizi choice. F2 in a text field does the same thing."""

import argparse
import fcntl
import os
import re
import subprocess
import tempfile
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("spelling", help="Arabizi letters or digits, such as eb3atlo")
parser.add_argument("choice", nargs="?", help="Arabic spelling, or = to preserve Latin text")
parser.add_argument("--forget", action="store_true", help="Return to the default suggestions")
args = parser.parse_args()
key, choice = args.spelling.lower(), (args.choice or "").strip()


def valid_key(word):
    return bool(re.fullmatch("[a-z2-9][a-z2-9']{0,63}", word) and re.search("[a-z]", word))


def valid_choice(word):
    return word == "=" or bool(
        re.fullmatch("[ء-غف-ْ ]{1,128}", word)
        and re.search("[ء-غف-ي]", word)
        and word.strip() == word
    )


if not valid_key(key):
    parser.error("Give one Arabizi spelling containing at least one Latin letter.")
if args.forget and args.choice is not None:
    parser.error("Choose a new spelling or use --forget alone.")
if not args.forget and not valid_choice(choice):
    parser.error("Give an Arabic word, a quoted Arabic phrase or =.")

config = Path(os.environ.get("XDG_CONFIG_HOME") or Path.home() / ".config")
prefs = Path(os.environ.get("FCITX_CONFIG_HOME") or config / "fcitx5") / "arabizi/personal.tsv"
prefs.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
directory = os.open(prefs.parent, os.O_RDONLY | os.O_DIRECTORY)
try:
    fcntl.flock(directory, fcntl.LOCK_EX)
    if prefs.is_symlink() or (
        prefs.exists() and (not prefs.is_file() or prefs.stat().st_size > 4194304)
    ):
        parser.error("Unexpected personal file. No changes made.")
    lines = prefs.read_text().splitlines() if prefs.exists() else []
    entries = {}
    for line in lines:
        if not line or line.startswith("#"):
            continue
        k, _, value = line.partition("\t")
        if not valid_key(k.lower()) or not valid_choice(value):
            parser.error(
                "Check the personal spelling file for an incomplete line. No changes made."
            )
        entries[k.lower()] = value
    if args.forget:
        entries.pop(key, None)
    else:
        entries[key] = choice
    text = "# Personal Arabizi spellings, one saved choice per key.\n"
    text += "".join(f"{k}\t{entries[k]}\n" for k in sorted(entries))
    if len(text.encode()) > 4194304:
        parser.error("The dictionary is full. No changes made.")
    with tempfile.NamedTemporaryFile(
        dir=prefs.parent, mode="w", encoding="utf-8", delete=False
    ) as tmp:
        try:
            tmp.write(text)
            tmp.flush()
            os.fsync(tmp.fileno())
            os.replace(tmp.name, prefs)
        finally:
            Path(tmp.name).unlink(missing_ok=True)
finally:
    os.close(directory)

try:
    subprocess.run(
        [
            "busctl",
            "--user",
            "--auto-start=no",
            "call",
            "org.fcitx.Fcitx5",
            "/controller",
            "org.fcitx.Fcitx.Controller1",
            "ReloadAddonConfig",
            "s",
            "arabizi",
        ],
        check=True,
        timeout=5,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
except (OSError, subprocess.SubprocessError):
    print("Saved locally. The changes will load the next time Fcitx starts.")
else:
    print(
        key,
        "→",
        "original suggestions"
        if args.forget
        else "keep the original Latin letters"
        if choice == "="
        else choice,
    )

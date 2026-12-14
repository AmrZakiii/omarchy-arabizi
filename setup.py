#!/usr/bin/env python3
"""Manage the current user's Egyptian Arabizi installation. Run without sudo."""

import argparse
import fcntl
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
from contextlib import contextmanager
from pathlib import Path

ROOT = Path(__file__).resolve().parent
STAGE = ROOT / "build/home/.local"
LIB = "lib/fcitx5/arabizi.so"
ADDON = "share/fcitx5/addon/arabizi.conf"
METHOD = "share/fcitx5/inputmethod/arabizi.conf"
MODEL = "share/fcitx5/arabizi/egyptian-ctc/"
# Install only known build outputs, never an entire home or arbitrary manifest paths.
BASE = {
    LIB,
    ADDON,
    METHOD,
    "share/icons/hicolor/scalable/apps/fcitx-arabizi.svg",
    *(
        "share/fcitx5/arabizi/" + name
        for name in (
            "arabizi.tsv",
            "egyptian.tsv",
            "dictionary.tsv",
            "dictionary.tsv.idx",
            "dictionary.tsv.idx.da",
            "emoji.tsv",
            "editor.py",
        )
    ),
    *(
        "share/licenses/omarchy-arabizi/" + name
        for name in (
            "LICENSE",
            "NOTICE.md",
            "OMARCHY-LICENSE",
            "DIALECT-LICENSE",
            "DICTIONARY-LICENSE",
            "EGYPTIAN-LICENSE",
        )
    ),
    *(
        f"share/fcitx5/themes/arabizi-{mode}/{name}"
        for mode in ("light", "dark")
        for name in ("theme.conf", "arabizi-choice.svg", "arabizi-panel.svg")
    ),
}
SMART = {
    MODEL + name
    for name in (
        "arabizi-ctc",
        "egyptian.onnx",
        "libonnxruntime.so.1",
        "LICENSE",
        "ThirdPartyNotices.txt",
        "SOURCES.md",
    )
}


class SetupError(Exception):
    """A conflict or missing precondition that the user can resolve."""


def xdg(variable, default):
    path = Path(os.environ.get(variable) or default)
    if not path.is_absolute() or ".." in path.parts or any(c in str(path) for c in "\n\r\0"):
        raise SetupError(f"Use a clean absolute path for {variable}.")
    return path


def sha(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def regular(path):
    if path.is_symlink() or (path.exists() and not path.is_file()):
        raise SetupError(f"Expected an ordinary file at {path}. Leaving it alone.")
    return path.exists()


def write_atomic(target, content, mode):
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=target.parent, delete=False) as stream:
        temp = Path(stream.name)
        try:
            if isinstance(content, bytes):
                stream.write(content)
            else:
                with content.open("rb") as source:
                    shutil.copyfileobj(source, stream)
            stream.flush()
            os.fchmod(stream.fileno(), mode)
            os.fsync(stream.fileno())
            temp.replace(target)
        finally:
            temp.unlink(missing_ok=True)


class Install:
    def __init__(self):
        home = xdg("HOME", Path.home())
        self.lib = home / ".local/lib"
        self.data = xdg("XDG_DATA_HOME", home / ".local/share")
        self.pkg = xdg("FCITX_DATA_HOME", self.data / "fcitx5")
        state = xdg("XDG_STATE_HOME", home / ".local/state")
        self.manifest = state / "omarchy-arabizi/install.json"
        self.roots = [str(p) for p in (self.lib, self.data, self.pkg)]
        if "\\" in str(self.lib):
            raise SetupError("Fcitx cannot load the module from a path containing a backslash.")

    def destination(self, name):
        if name not in BASE | SMART:
            raise SetupError(f"Unexpected file in the installation record: {name}")
        if name.startswith("lib/"):
            directory, suffix = self.lib, name.removeprefix("lib/")
        elif name.startswith("share/fcitx5/"):
            directory, suffix = self.pkg, name.removeprefix("share/fcitx5/")
        else:
            directory, suffix = self.data, name.removeprefix("share/")
        current = directory
        for part in Path(suffix).parts[:-1]:
            current /= part
            if current.is_symlink() or (current.exists() and not current.is_dir()):
                raise SetupError(f"Expected an ordinary directory at {current}.")
        return directory / suffix

    @contextmanager
    def lock(self):
        directory = self.manifest.parent
        if directory.is_symlink():
            raise SetupError(f"Refusing symlink at {directory}")
        directory.mkdir(parents=True, mode=0o700, exist_ok=True)
        fd = os.open(directory, os.O_DIRECTORY | os.O_RDONLY)
        try:
            fcntl.flock(fd, fcntl.LOCK_EX)
            yield
        finally:
            os.close(fd)

    def installed(self):
        if not regular(self.manifest):
            return {}
        record = json.loads(self.manifest.read_text())
        if (
            not isinstance(record, dict)
            or record.get("schema") != 1
            or record.get("roots") != self.roots
            or not isinstance(record.get("files"), dict)
            or set(record["files"]) not in (BASE, BASE | SMART)
        ):
            raise SetupError(
                "Unexpected install record or changed data roots. Check " + str(self.manifest)
            )
        return record["files"]

    def verify(self, previous, desired):
        for name in sorted(set(previous) | desired):
            target = self.destination(name)
            if regular(target):
                if name not in previous:
                    raise SetupError(f"Another installation owns {target}. No files changed.")
                if sha(target) != previous[name]:
                    raise SetupError(
                        f"File changed since installation: {target}. Back up or move it first."
                    )

    def check(self):
        previous = self.installed()
        if not previous:
            raise SetupError("No installation recorded for this account.")
        self.verify(previous, set())
        for name in previous:
            path = self.destination(name)
            if not path.exists():
                raise SetupError(f"Missing {path}. Run ./setup.py install to restore it.")
            if name.endswith("/arabizi-ctc") and not os.access(path, os.X_OK):
                raise SetupError(f"Cannot execute {path}")
        kind = "smart" if SMART.intersection(previous) else "light"
        print(f"Verified {len(previous)} installed files ({kind}).")

    def contents(self, name):
        source = STAGE / name
        if name == ADDON:
            # A user-local plugin need not change FCITX_ADDON_DIRS or a systemd unit.
            # Fcitx adds the shared-library suffix when opening the module.
            path = self.destination(LIB).with_suffix("")
            text = source.read_text()
            if "\nLibrary=arabizi\n" not in text:
                raise SetupError("Unexpected Fcitx registration file in build/home.")
            return text.replace("\nLibrary=arabizi\n", f"\nLibrary={path}\n").encode()
        return source

    def change(self, action):
        previous = self.installed()
        desired = set()
        if action != "uninstall":
            desired = BASE | (SMART if (STAGE / MODEL).exists() else set())
            for name in sorted(desired):
                source = STAGE / name
                if not regular(source) or not source.stat().st_size:
                    raise SetupError(f"Missing {source}. Run ./build.sh --fetch first.")
            self.contents(ADDON)
        elif not previous:
            print("No installation recorded. Nothing to remove.")
            return
        self.verify(previous, desired)
        if action == "plan":
            for name in sorted(set(previous) | desired):
                label = "remove" if name not in desired else "update" if name in previous else "add"
                print(f"{label:6} {self.destination(name)}")
            print(f"Record {self.manifest}")
            print(
                "No changes made. Your input groups, shortcuts and active theme stay as they are."
            )
            return

        # Save changed files in a private directory until the manifest is committed.
        with tempfile.TemporaryDirectory(dir=self.manifest.parent) as tmp:
            rollback = []
            hashes = {}
            # Registration comes last so a new plugin can only be found after its data.
            order = sorted(set(previous) | desired, key=lambda n: (n in (ADDON, METHOD), n))
            try:
                for name in order:
                    target = self.destination(name)
                    before = None
                    if target.exists():
                        before = Path(tmp) / name
                        before.parent.mkdir(parents=True, exist_ok=True)
                        shutil.copy2(target, before)
                    rollback.append((target, before))
                    if name not in desired:
                        target.unlink(missing_ok=True)
                        continue
                    mode = 0o755 if name in (LIB, MODEL + "arabizi-ctc") else 0o644
                    write_atomic(target, self.contents(name), mode)
                    hashes[name] = sha(target)
                if desired:
                    record = {"schema": 1, "roots": self.roots, "files": hashes}
                    write_atomic(
                        self.manifest, (json.dumps(record, indent=2) + "\n").encode(), 0o600
                    )
                else:
                    self.manifest.unlink()
            except BaseException:
                for target, before in reversed(rollback):
                    if before is None:
                        target.unlink(missing_ok=True)
                    else:
                        write_atomic(target, before, before.stat().st_mode & 0o777)
                raise
        for name in set(previous) - desired:
            folder = self.destination(name).parent
            if folder.name in (
                "arabizi",
                "egyptian-ctc",
                "arabizi-dark",
                "arabizi-light",
                "omarchy-arabizi",
            ):
                try:
                    folder.rmdir()
                except OSError:
                    pass  # Preserve any user additions.
        if desired:
            self.check()
            print(
                "Restart Fcitx, then run ./setup.py enable or add Egyptian Arabizi in fcitx5-configtool."
            )
        else:
            print(
                "Removed the managed files. Saved spellings are intact. Restart Fcitx to unload the plugin."
            )


def controller(method, *values):
    command = [
        "busctl",
        "--user",
        "--auto-start=no",
        "--json=short",
        "call",
        "org.fcitx.Fcitx5",
        "/controller",
        "org.fcitx.Fcitx.Controller1",
        method,
        *values,
    ]
    result = subprocess.run(command, capture_output=True, text=True, timeout=8)
    if result.returncode:
        raise SetupError(f"Cannot call Fcitx {method}. Is Fcitx running? {result.stderr.strip()}")
    return json.loads(result.stdout)["data"] if result.stdout.strip() else []


def change_group(enable):
    # Only touch the live group on an explicit enable/disable command.
    group = subprocess.check_output(
        ["fcitx5-remote", "--check", "-q"], text=True, timeout=5
    ).strip()
    if not group:
        raise SetupError("No active Fcitx input group. Start Fcitx first.")
    if enable and not any(im[0] == "arabizi" for im in controller("AvailableInputMethods")[0]):
        raise SetupError(
            "Fcitx has not discovered Egyptian Arabizi. Restart Fcitx after installing."
        )

    def read():
        return controller("InputMethodGroupInfo", "s", group)[:2]

    def write(layout, items):
        controller(
            "SetInputMethodGroupInfo",
            "ssa(ss)",
            group,
            layout,
            str(len(items)),
            *(field for pair in items for field in pair),
        )
        controller("Save")

    layout, items = read()
    present = any(name == "arabizi" for name, _ in items)
    if present == enable:
        print(f"No change needed in {group}.")
        return
    new = items + [["arabizi", ""]] if enable else [pair for pair in items if pair[0] != "arabizi"]
    if not items or not new:
        raise SetupError("Add a fallback keyboard to this group before changing it.")
    if read() != [layout, items]:
        raise SetupError("The input group changed. Please retry.")
    try:
        write(layout, new)
        if read() != [layout, new]:
            raise SetupError("Fcitx did not confirm the requested change.")
    except BaseException:
        if read() == [layout, new]:
            write(layout, items)
        raise
    print(f"Egyptian Arabizi {'enabled' if enable else 'disabled'} in {group}.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "action",
        choices=["plan", "install", "check", "enable", "disable", "uninstall"],
        help="plan previews an install. Only enable and disable update a running Fcitx group.",
    )
    action = parser.parse_args().action
    if os.geteuid() == 0:
        raise SetupError("Use a regular account. System packaging uses CMake with DESTDIR.")
    app = Install()
    if action in ("install", "uninstall"):
        with app.lock():
            app.change(action)
    elif action == "check":
        app.check()
    elif action in ("enable", "disable"):
        if action == "enable":
            app.check()
        change_group(action == "enable")
    else:
        app.change(action)


if __name__ == "__main__":
    try:
        main()
    except (OSError, SetupError, ValueError, subprocess.SubprocessError) as err:
        sys.exit(f"Arabizi: {err}")

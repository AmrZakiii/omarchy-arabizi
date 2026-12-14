#!/usr/bin/env python3
"""Verify two entry modes and model failure fallback on fresh Fcitx buses."""

import argparse
import os
import shutil
import subprocess
import tempfile
import time
from pathlib import Path

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument(
    "--idle", action="store_true", help="verify the actual five-minute idle timeout"
)
idle = parser.parse_args().idle
profiles = ("smart",) if idle else ("smart", "light", "unreadable", "slow")
for profile in profiles:
    with tempfile.TemporaryDirectory(prefix="arabizi-ctc-test-") as tmp:
        lab = Path(tmp)
        home = lab / "home"
        shutil.copytree(root / "build/home", home)
        for f in ("config", "profile"):
            shutil.copy2(root / "tests/fixtures" / f, home / ".config/fcitx5" / f)
        ctc = home / ".local/share/fcitx5/arabizi/egyptian-ctc"
        if profile == "light":
            shutil.rmtree(ctc)
        if profile == "unreadable":
            (ctc / "egyptian.onnx").write_bytes(b"invalid")
        if profile == "slow":
            # A deliberately slow, separate worker. Its stale guesses must
            # never leak into the next input, and typing must still work.
            (ctc / "arabizi-ctc").write_text("""#!/usr/bin/python3
import socket,time
s = socket.socket(fileno=0)
s.send(b'+')
while s.recv(256):
    time.sleep(.08)
    s.send('خطأ'.encode())
""")
        env = dict(
            PATH="/usr/bin:/bin",
            HOME=str(home),
            USER=os.environ.get("USER", "test"),
            LANG="C.UTF-8",
            XDG_RUNTIME_DIR=tmp,
            ARABIZI_LAB=tmp,
            FCITX_ADDON_DIRS=f"/usr/lib/fcitx5:{home}/.local/lib/fcitx5",
            EXPECT_MODEL=str(int(profile == "smart")),
            TEST_EXPIRY=str(int(idle)),
        )
        start = time.monotonic()
        result = subprocess.run(
            ["dbus-run-session", "--", "bash", "tests/run-profile.sh"],
            env=env,
            cwd=root,
            text=True,
            capture_output=True,
            timeout=345 if idle else 15,
        )
        if result.returncode:
            raise RuntimeError(f"{profile} failed. {result.stdout[-500:]} {result.stderr[-800:]}")
        print(profile, "passed", round(time.monotonic() - start, 2), "seconds")
        if profile == "smart":
            print(
                *(
                    line
                    for line in result.stderr.splitlines()
                    if "Active model" in line or "Idle" in line
                ),
                sep="\n",
            )

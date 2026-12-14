"""Watch only the disposable helper launched in this test profile."""

import os
import select
import time
from pathlib import Path

lab = Path(os.environ["ARABIZI_LAB"])
assert lab == Path(os.environ["XDG_RUNTIME_DIR"])
assert Path.home() == lab / "home"
worker = Path.home() / ".local/share/fcitx5/arabizi/egyptian-ctc/arabizi-ctc"
pids = []
for exe in Path("/proc").glob("[0-9]*/exe"):
    try:
        if exe.readlink() == worker:
            pids.append(int(exe.parent.name))
    except OSError:
        continue
assert len(pids) == 1, pids
started = time.monotonic()
fd = os.pidfd_open(pids[0])
try:
    done, _, _ = select.select([fd], [], [], 318)
    duration = time.monotonic() - started
    print(f"Idle helper exited after {duration:.1f} s" if done else "Idle shutdown failed")
    assert done and 294 < duration < 318
finally:
    os.close(fd)

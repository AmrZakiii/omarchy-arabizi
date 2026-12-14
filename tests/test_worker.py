#!/usr/bin/env python3
"""Check the local ONNX helper on fixed inputs and close the private socket."""

import socket
import statistics
import subprocess
import time
from pathlib import Path

root = Path(__file__).resolve().parents[1]
worker = root / "build/home/.local/share/fcitx5/arabizi/egyptian-ctc/arabizi-ctc"
samples = [
    "2oleely",
    "2olily",
    "so2al",
    "7aga",
    "3ayza",
    "t2oleely",
    "eb3atlo",
    "ta2reban",
    "2ololy",
    "fahmany",
]
sock, other = socket.socketpair(socket.AF_UNIX, socket.SOCK_SEQPACKET)
with sock, other, subprocess.Popen([worker], stdin=other, env={"PATH": "/usr/bin:/bin"}) as child:
    other.close()
    try:
        sock.settimeout(5)
        assert sock.recv(32) == b"+"
        for invalid in [b"12:30", b"xx/X", "س".encode(), b"1", b"abc "]:
            sock.send(invalid)
            assert sock.recv(256) == b"-"
        times = []
        results = {}
        for word in samples * 25:
            start = time.monotonic()
            sock.send(word.encode())
            answer = sock.recv(256).decode()
            times.append((time.monotonic() - start) * 1000)
            assert results.setdefault(word, answer) == answer
        assert results["2oleely"] == "قوليلي"
        assert results["ta2reban"] == "تقريبا"
        print(
            "Worker p50, p95, p99 in ms",
            *(round(statistics.quantiles(times, n=100)[i - 1], 2) for i in (50, 95, 99)),
        )
        print(
            next(
                line
                for line in Path(f"/proc/{child.pid}/status").read_text().splitlines()
                if line.startswith("VmRSS:")
            )
        )
    finally:
        sock.close()
    assert child.wait(timeout=4) == 0
print("Local worker validation, deterministic output and shutdown passed.")

#!/usr/bin/env python3
"""Prepare the two pinned public word lists. Downloads require --fetch."""

import argparse
import hashlib
import shutil
import subprocess
import tarfile
import tempfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CACHE = ROOT / "build/cache"
DATA = ROOT / "build/data"
BIN = ROOT / "build/cmake/src"
LAREN = "laren-0.3.5.tar.gz"
CAMEL = "DA_freq_lists.tsv.zip"
ARCHIVES = {
    LAREN: (
        "https://codeload.github.com/mmaher88/laren/tar.gz/refs/tags/v0.3.5",
        "2052d84861123f77390f3d0f0c748517bcdf2cb9474477e8f3bfb9d144b087fc",
    ),
    CAMEL: (
        "https://github.com/CAMeL-Lab/Camel_Arabic_Frequency_Lists/releases/download/v1.0/" + CAMEL,
        "7684ad364cae59f23a917424b96377a188e5db8ced1d1a71bac1f3049ff7e0e5",
    ),
}
TABLES = {
    "dictionary.tsv": "b24dc3860169018332d2fcef06e76855595e165b71f12b34ed8cad8b13f86a27",
    "emoji.tsv": "e05f85890106d0297654f68041db9ec49d4897e5cb1b8db255c230cb989b2962",
}
RANK_SHA = "09c2b50047ab0fe4b007e0eded1740ab0704d185631ea8102c0cad1d76794022"


def checksum(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def verify(path, expected):
    if checksum(path) != expected:
        raise SystemExit(
            f"Checksum mismatch for {path.name}. Review the pinned source before retrying."
        )


def prepare(fetch):
    CACHE.mkdir(parents=True, exist_ok=True)
    DATA.mkdir(parents=True, exist_ok=True)
    for name, (url, sha) in ARCHIVES.items():
        path = CACHE / name
        if not path.is_file():
            if not fetch:
                raise SystemExit(
                    f"Missing {path}. Run ./build.sh --fetch once or supply both pinned archives."
                )
            print(f"Fetching {name} …", flush=True)
            with tempfile.TemporaryDirectory(dir=CACHE) as temp:
                tmp = Path(temp) / name
                try:
                    subprocess.run(["bash", ROOT / "tools/download.sh", url, tmp], check=True)
                except subprocess.CalledProcessError:
                    raise SystemExit(
                        f"Could not fetch {name}. Check your connection and retry."
                    ) from None
                verify(tmp, sha)
                tmp.replace(path)
        verify(path, sha)
    # Read only the two data files. Never run scripts from the downloaded tarball.
    with tarfile.open(CACHE / LAREN, "r:gz") as tar:
        for name, sha in TABLES.items():
            target = DATA / name
            if target.is_file() and checksum(target) == sha:
                continue
            with tempfile.TemporaryDirectory(dir=DATA) as temp:
                temp_path = Path(temp) / name
                with (
                    tar.extractfile(f"laren-0.3.5/data/{name}") as source,
                    temp_path.open("wb") as dest,
                ):
                    shutil.copyfileobj(source, dest)
                verify(temp_path, sha)
                temp_path.replace(target)
    print("Verified Laren v0.3.5 dictionary and CAMeL DA v1.0 archive.")


def compile_tables():
    with tempfile.TemporaryDirectory(dir=DATA) as temp:
        packed = Path(temp) / "dictionary.tsv.idx"
        ranks = Path(temp) / "dictionary.tsv.idx.da"
        subprocess.run([BIN / "arabizi-compile", DATA / "dictionary.tsv", packed], check=True)
        # Pass the decompressed bytes, not the underlying archive's file descriptor.
        with zipfile.ZipFile(CACHE / CAMEL) as archive, archive.open("DA_freq_lists.tsv") as counts:
            with subprocess.Popen(
                [BIN / "arabizi-counts", packed, ranks], stdin=subprocess.PIPE
            ) as proc:
                with proc.stdin:
                    shutil.copyfileobj(counts, proc.stdin)
                if proc.wait():
                    raise SystemExit("Cannot align the CAMeL word counts")
        verify(ranks, RANK_SHA)
        for path in (packed, ranks):
            path.replace(DATA / path.name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fetch", action="store_true", help="download missing pinned archives")
    parser.add_argument(
        "--compile", action="store_true", help="build verified lookup tables after CMake"
    )
    args = parser.parse_args()
    if args.compile:
        if args.fetch:
            parser.error("Prepare the word lists before compiling them.")
        for name, sha in TABLES.items():
            verify(DATA / name, sha)
        verify(CACHE / CAMEL, ARCHIVES[CAMEL][1])
        compile_tables()
    else:
        prepare(args.fetch)

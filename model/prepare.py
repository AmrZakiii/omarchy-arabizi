#!/usr/bin/env python3
"""Verify local demo assets, or fetch the exact public releases on explicit request."""

import argparse
import hashlib
import shutil
import subprocess
import tempfile
from io import BytesIO
from pathlib import Path
from zipfile import ZipFile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
CACHE = ROOT / "build/model-cache"
DEMO = (
    "https://huggingface.co/spaces/Aser01/franco-egyptian-arabizi-demo/resolve/"
    "2e2beac3d1baf337fdc18c7ade9445aafcbff4e7/"
)
HEADER = (
    "https://raw.githubusercontent.com/microsoft/onnxruntime/v1.20.1/"
    "include/onnxruntime/core/session/onnxruntime_c_api.h"
)
WHEEL = (
    "https://files.pythonhosted.org/packages/94/b5/"
    "cd55e7f1dfcf2e5fbf3a6915a8c6b4cf81df091e81de2db40e58357ffba4/"
    "onnxruntime-1.32.0-cp314-cp314-manylinux_2_28_x86_64.whl"
)
WHEEL_SHA = "48b878f9551d465aa79ee94ecaf49a1f6b5d27f2975efa775ded374db14d0af1"
HASHES = {
    "tctc_int8.onnx": "68b701ab860168654cd89361cf588feb1dd19cea1992eaf7d3ab3c1ce60c55b8",
    "vocab.json": "e1db0b3eec32ad426cf174bc736189b7c6edb9e7d57ec740805aa75c385745bf",
    "onnxruntime_c_api.h": "573a117ae6b83ead7f53da6cedaa0d7b7d9cdb45c0ba4726bac9081e67696a82",
    "libonnxruntime.so.1": "6c1585d1bbf45b0712ea4a21b705c5fcb4ba04ff2e30f1fbf81a49faf658638f",
    "LICENSE": "2f07c72751aed99790b8a4869cf2311df85a860b22ded05fa22803587a48922c",
    "ThirdPartyNotices.txt": "d8696258afcf9df7827a5e01d6b6d55ee9b461b4e82020f5f48242deb9cc2270",
}


def download(url, digest):
    name = url.rsplit("/", 1)[1]
    print(f"Fetching {name} …", flush=True)
    with tempfile.TemporaryDirectory() as folder:
        target = Path(folder) / "asset"
        try:
            subprocess.run(["bash", ROOT / "tools/download.sh", url, target], check=True)
        except subprocess.CalledProcessError:
            raise SystemExit(f"Could not fetch {name}. Retry or build without --smart.") from None
        data = target.read_bytes()
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f"Unexpected release content from {url}")
    return data


def fetch():
    # Extract only the public C library and notices. No wheel code is run.
    assets = {
        name: download(DEMO + name, HASHES[name]) for name in ("tctc_int8.onnx", "vocab.json")
    }
    assets["onnxruntime_c_api.h"] = download(HEADER, HASHES["onnxruntime_c_api.h"])
    with ZipFile(BytesIO(download(WHEEL, WHEEL_SHA))) as z:
        assets["libonnxruntime.so.1"] = z.read("onnxruntime/capi/libonnxruntime.so.1.32.0")
        for name in ("LICENSE", "ThirdPartyNotices.txt"):
            assets[name] = z.read("onnxruntime/" + name)
    CACHE.mkdir(mode=0o700, parents=True, exist_ok=True)
    for name, data in assets.items():
        if hashlib.sha256(data).hexdigest() != HASHES[name]:
            raise ValueError(f"Unexpected asset {name}")
        with tempfile.NamedTemporaryFile(dir=CACHE, delete=False) as tmp:
            tmp.write(data)
        Path(tmp.name).replace(CACHE / name)


def verify():
    for name, digest in HASHES.items():
        file = CACHE / name
        if not file.is_file():
            raise SystemExit("Missing local model cache. Run ./build.sh --fetch --smart first.")
        if hashlib.sha256(file.read_bytes()).hexdigest() != digest:
            raise SystemExit(
                f"Failed checksum for {name}. Move the invalid file aside and use ./build.sh --fetch --smart."
            )
    print("Egyptian model, vocabulary and CPU runtime checksums passed.")


def stage(target):
    target.mkdir(mode=0o700, parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(
            ["python3", "-I", HERE / "vocab.py", CACHE / "vocab.json", Path(tmp) / "vocab.inc"],
            check=True,
        )
        subprocess.run(
            [
                "c++",
                "-std=c++20",
                "-O3",
                "-Wall",
                "-Wextra",
                "-I",
                CACHE,
                "-I",
                tmp,
                HERE / "egyptian.cpp",
                "-L",
                CACHE,
                "-Wl,-rpath,$ORIGIN",
                "-l:libonnxruntime.so.1",
                "-o",
                Path(tmp) / "arabizi-ctc",
            ],
            check=True,
        )
        shutil.copy2(Path(tmp) / "arabizi-ctc", target / "arabizi-ctc")
    shutil.copyfile(CACHE / "tctc_int8.onnx", target / "egyptian.onnx")
    for name in ("libonnxruntime.so.1", "LICENSE", "ThirdPartyNotices.txt"):
        shutil.copyfile(CACHE / name, target / name)
    shutil.copyfile(HERE / "SOURCES.md", target / "SOURCES.md")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--fetch", action="store_true", help="download pinned files for this computer"
    )
    parser.add_argument(
        "--stage", type=Path, metavar="DIR", help="build the optional local helper in DIR"
    )
    args = parser.parse_args()
    if args.fetch and not all((CACHE / key).is_file() for key in HASHES):
        fetch()
    verify()
    if args.stage:
        stage(args.stage)

#!/usr/bin/env bash
# Package one reviewed Git tree. Never copy a working directory or user data.
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
git rev-parse --is-inside-work-tree >/dev/null
case "$*" in
    "") tree=$(git rev-parse --verify HEAD) ;;
    --staged)
        git diff --cached --check
        tree=$(git write-tree)
        ;;
    *) echo "Usage: ./tools/source.sh [--staged]" >&2; exit 2 ;;
esac
git cat-file -e "$tree:AGENTS.md"
git cat-file -e "$tree:src/core/phone_weights.h"
git cat-file -e "$tree:NOTICE.md"
python3 -I - "$tree" <<'PY'
import re
import subprocess
import sys

listing = subprocess.check_output(["git","ls-tree","-r","-z",sys.argv[1]])
private = re.compile(
    r"(^|/)(build|dist|versions|backups?|\.config|\.local|\.cache|\.venv|__pycache__|node_modules)(/|$)"
    r"|(^|/)(\.env[^/]*|(?:arabizi-)?personal\.tsv|word_history[^/]*|vocab\.(json|inc)|dictionary\.tsv.*|DA_freq_lists.*)$"
    r"|\.(?:so(?:\.\d+)*|o|a|onnx|whl|pyc|rank|tar|gz|zip|mp4|log|pem|key)$", re.I)
count = 0
for entry in listing.split(b"\0"):
    if not entry:
        continue
    meta, raw = entry.split(b"\t",1)
    path = raw.decode()
    if meta.split()[0] not in [b"100644", b"100755"] or private.search(path):
        raise SystemExit(f"Review this path before packaging: {path}")
    count += 1
print(f"Packaging {count} tracked files.")
PY
mkdir -p dist
tmp=$(mktemp -d "$PWD/dist/staging.XXXXXXXX")
trap 'rm -rf -- "$tmp"' EXIT
name=omarchy-arabizi-source.tar.gz
flags=()
if [[ -n ${SOURCE_DATE_EPOCH:-} ]]; then
    flags+=("--mtime=@${SOURCE_DATE_EPOCH}")
fi
git archive --format=tar --prefix=omarchy-arabizi/ "${flags[@]}" "$tree" | gzip -n -9 >"$tmp/$name"
(cd "$tmp" && sha256sum "$name" >"$name.sha256")
mv "$tmp/$name" "$tmp/$name.sha256" dist/
(cd dist && sha256sum --check "$name.sha256")
echo "Ready in dist/$name"

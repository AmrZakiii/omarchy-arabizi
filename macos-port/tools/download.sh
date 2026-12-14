#!/usr/bin/env bash
# Internal helper. Callers supply a fresh temporary path and check the SHA-256
# before moving a file into the cache, extracting it or running a compiler.
set -euo pipefail
[[ $# == 2 && $1 == https://* && ! -e $2 && ! -L $2 ]] || exit 2
exec curl -q --fail --silent --show-error --location --proto '=https' --proto-redir '=https' \
    --connect-timeout 15 --max-time 180 --retry 2 --retry-delay 2 --retry-all-errors \
    --max-filesize 67108864 --output "$2" -- "$1"

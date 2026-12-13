#!/bin/sh
# Verifies every patch signature against the executables: that each in-scope
# site is found at exactly one place and that the patched bytes decode to the
# intended jump / NOPs. Needs python3 + objdump (binutils).
# Set SAM2017_BIN to a folder holding the editor and/or game .exe files
# (any build), or pass exe paths as arguments.
set -e
cd "$(dirname "$0")"
if [ -n "$1" ]; then
    python3 ../tools/verify_patch.py "$@"
elif [ -n "$SAM2017_BIN" ]; then
    python3 ../tools/verify_patch.py
else
    echo "set SAM2017_BIN to the folder with the exe(s), or pass exe paths as arguments"; exit 1
fi

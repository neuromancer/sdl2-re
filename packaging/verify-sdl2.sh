#!/usr/bin/env bash
# The compatibility shim loads SDL3 at runtime outside the normal link closure.
set -euo pipefail
stage=${1:?usage: verify-sdl2.sh STAGED_DIRECTORY}
found=false
for lib in "$stage"/SDL2.dll "$stage"/libSDL2*; do
    [[ -f $lib ]] || continue
    found=true
    if LC_ALL=C grep -aqE 'SDL2COMPAT|SDL3\.dll|libSDL3\.' "$lib"; then
        echo "Package the native SDL2 runtime: $lib loads SDL3." >&2
        exit 1
    fi
done
"$found"

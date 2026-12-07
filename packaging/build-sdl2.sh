#!/usr/bin/env bash
# Build native SDL2 for a portable macOS or MSYS2 package. Both projects need
# the same runtime even when the package manager supplies an SDL3-backed shim.
set -euo pipefail
prefix=${1:?usage: build-sdl2.sh PREFIX}
mkdir -p "$prefix"
prefix=$(cd "$prefix" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"
version=2.32.10
curl -fsSL --retry 3 --connect-timeout 15 --max-time 180 \
    -o SDL2.tar.gz "https://github.com/libsdl-org/SDL/releases/download/release-$version/SDL2-$version.tar.gz"
hash=$(cmake -E sha256sum SDL2.tar.gz)
test "${hash%% *}" = 5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165
tar -xzf SDL2.tar.gz
install_prefix=$prefix
if [[ -n ${MINGW_PREFIX:-} ]]; then install_prefix=$(cygpath -m "$prefix"); fi
cmake -S "SDL2-$version" -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$install_prefix" -DCMAKE_INSTALL_NAME_DIR="$install_prefix/lib" \
    -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST=OFF -DSDL_TESTS=OFF -DSDL_HIDAPI=ON
cmake --build build --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-3}"
cmake --install build
cp "SDL2-$version/LICENSE.txt" "$prefix/LICENSE.txt"

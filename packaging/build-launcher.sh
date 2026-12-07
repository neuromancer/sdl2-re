#!/usr/bin/env bash
# Run in the consuming game's source directory. Additional arguments are
# CMake configure options (for example a required rendering backend).
set -euo pipefail
build=${1:?usage: build-launcher.sh BUILD_DIR TARGET [CMAKE_OPTION ...]}
target=${2:?}
shift 2
export CARGO_PROFILE_RELEASE_LTO=${CARGO_PROFILE_RELEASE_LTO:-false}
args=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DSDL2_RE_LAUNCHER=ON)
if [[ -n ${SDL2DIR:-} ]]; then args+=("-DCMAKE_PREFIX_PATH=$SDL2DIR"); fi
if [[ -n ${MINGW_PREFIX:-} ]]; then
    # Match the C++ ABI used by the MSYS2 CLANG64 Rust toolchain.
    export CC=clang CXX=clang++
    args+=("-DRust_COMPILER=$(cygpath -m "$MINGW_PREFIX/bin/rustc.exe")"
           "-DRust_CARGO=$(cygpath -m "$MINGW_PREFIX/bin/cargo.exe")")
fi
cmake -S . -B "$build" "${args[@]}" "$@"
cmake --build "$build" --config Release --target "$target" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-3}"

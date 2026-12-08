#!/usr/bin/env bash
# Run in the consuming game's source directory. Additional arguments are
# CMake configure options (for example a required rendering backend).
set -euo pipefail
build=${1:?usage: build-launcher.sh BUILD_DIR TARGET [CMAKE_OPTION ...]}
target=${2:?}
shift 2
cmake_command=${CMAKE:-cmake}
source_dir=${SDL2_RE_LAUNCHER_SOURCE:-.}
config=${CMAKE_BUILD_TYPE:-Release}
export CARGO_PROFILE_RELEASE_LTO=${CARGO_PROFILE_RELEASE_LTO:-false}
args=("-DCMAKE_BUILD_TYPE=$config" -DSDL2_RE_LAUNCHER=ON)
if [[ ! -f $build/CMakeCache.txt && -z ${CMAKE_GENERATOR:-} ]] && command -v ninja >/dev/null; then
    args+=(-G Ninja)
fi
if [[ -n ${SDL2DIR:-} ]]; then args+=("-DCMAKE_PREFIX_PATH=$SDL2DIR"); fi
if [[ -n ${MINGW_PREFIX:-} ]]; then
    # Match the C++ ABI used by the MSYS2 CLANG64 Rust toolchain.
    export CC=clang CXX=clang++
    args+=("-DRust_COMPILER=$(cygpath -m "$MINGW_PREFIX/bin/rustc.exe")"
           "-DRust_CARGO=$(cygpath -m "$MINGW_PREFIX/bin/cargo.exe")")
fi
"$cmake_command" -S "$source_dir" -B "$build" "${args[@]}" "$@"
"$cmake_command" --build "$build" --config "$config" --target "$target" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-3}"

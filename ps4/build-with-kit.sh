#!/usr/bin/env bash
# Experimental PS4SX2 build using the public ps4-kit. Run from any directory.
# Requires a full PacBrew OpenOrbis SDK (not the standalone upstream tarball).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
export PS4_KIT="${PS4_KIT:-$HOME/ps4-kit}"
export PSB="${PSB:-$HOME/ps4kit-build}"
export OPENORBIS="${OPENORBIS:-/opt/pacbrew/ps4/openorbis}"
export PS4_SYSROOT="${PS4_SYSROOT:-$PSB/sysroot}"
export PS4_MESA_BUILD="${PS4_MESA_BUILD:-$PSB/build/mesa}"
export JOBS="${JOBS:-2}"
BUILD="${PCSX2PS4_BUILD:-$HOME/pcsx2ps4-build}"
export PS4DEPS="${PS4DEPS:-$BUILD/deps}"
LOGS="$BUILD/logs"
mkdir -p "$LOGS" "$PS4DEPS" "$PS4_SYSROOT/lib"

stage() {
    local name="$1"; shift
    echo "== $name =="
    "$@" 2>&1 | tee "$LOGS/$name.log"
}
need_file() {
    [[ -s "$1" ]] || { echo "Required file missing: $1" >&2; exit 1; }
}
for f in cmake/ps4.cmake include/math.h lib/crt1.o link.x; do
    need_file "$OPENORBIS/$f"
done
for t in clang-21 clang++-21 ld.lld-21 llvm-ar-21 llvm-ranlib-21 cmake ninja glslangValidator git; do
    command -v "$t" >/dev/null
done
need_file "$PS4_KIT/toolchain/env.sh"
source "$PS4_KIT/toolchain/env.sh"
# Preserve existing SDK and build files. On a clean runner, compile missing libraries.
if [[ ! -s "$PS4_SYSROOT/lib/libc++.a" || ! -s "$PS4_SYSROOT/lib/libc++abi.a" ]]; then
    chmod +x "$PS4_KIT/toolchain/prepare-sysroot.sh" "$PS4_KIT/toolchain/ucontext-overlay.sh"
    stage libcxx bash "$PS4_KIT/toolchain/build-libcxx.sh"
fi
need_file "$PS4_SYSROOT/lib/libc++.a"
need_file "$PS4_SYSROOT/lib/libc++abi.a"
if [[ ! -s "$PS4_SYSROOT/lib/libz.a" ]]; then
    # Never use the Linux host libz; copy only from the target SDK.
    for z in "$OPENORBIS/usr/lib/libz.a" "$OPENORBIS/lib/libz.a"; do
        if [[ -s "$z" ]]; then
            cp "$z" "$PS4_SYSROOT/lib/libz.a"
            break
        fi
    done
fi
need_file "$PS4_SYSROOT/lib/libz.a"
GLSLANG_SRC="$PS4DEPS/glslang-15.1.0"
if [[ ! -d "$GLSLANG_SRC/.git" ]]; then
    git clone --depth 1 --branch 15.1.0 https://github.com/KhronosGroup/glslang.git "$GLSLANG_SRC"
fi
# The PS4 shaderc shim explicitly supports glslang 15. Configure with a static
# compiler probe, not a Linux executable. Install the actual target libraries.
stage glslang-configure ps4_cmake --fresh -S "$GLSLANG_SRC" -B "$BUILD/glslang" -G Ninja \
    -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
    -DCMAKE_AR="$(command -v llvm-ar-21)" -DCMAKE_RANLIB="$(command -v llvm-ranlib-21)" \
    -DCMAKE_INSTALL_PREFIX="$PS4_SYSROOT" -DCMAKE_INSTALL_LIBDIR=lib \
    -DBUILD_SHARED_LIBS=OFF -DENABLE_OPT=OFF -DENABLE_HLSL=OFF \
    -DENABLE_GLSLANG_BINARIES=OFF -DGLSLANG_TESTS=OFF
stage glslang-build cmake --build "$BUILD/glslang" --parallel "$JOBS"
stage glslang-install cmake --install "$BUILD/glslang"
need_file "$PS4_SYSROOT/lib/libglslang.a"
need_file "$PS4_SYSROOT/lib/libglslang-default-resource-limits.a"

# Mesa's PS4 port previously selected an unavailable qsort_s declaration on
# this SDK. Retry only this known failure, preserving the original source.
if [[ ! -s "$PS4_MESA_BUILD/src/amd/vulkan/libvulkan_radeon.a" ]]; then
    if ! stage mesa bash "$PS4_KIT/gpu/build-mesa.sh"; then
        qsort="$PSB/src/mesa/src/util/u_qsort.h"
        if grep -q 'qsort_s' "$LOGS/mesa.log" && [[ -f "$qsort" ]] && grep -q '^#elif HAVE_QSORT_S' "$qsort"; then
            sed -i.ps4sx2-backup 's/^#elif HAVE_QSORT_S/#elif 0/' "$qsort"
            stage mesa-retry bash "$PS4_KIT/gpu/build-mesa.sh"
        else
            exit 1
        fi
    fi
fi
need_file "$PS4_MESA_BUILD/src/amd/vulkan/libvulkan_radeon.a"
# Dependencies documented in ps5/README.md; the PS4 Makefile builds ryml from
# sources and uses only shaderc's headers.
if [[ ! -d "$PS4DEPS/ryml/.git" ]]; then
    git clone https://github.com/biojppm/rapidyaml.git "$PS4DEPS/ryml"
    git -C "$PS4DEPS/ryml" checkout --detach 0cd25a1
    git -C "$PS4DEPS/ryml" submodule update --init --recursive
fi
if [[ ! -d "$PS4DEPS/shaderc/.git" ]]; then
    git clone --depth 1 --branch v2026.2 https://github.com/google/shaderc.git "$PS4DEPS/shaderc"
fi
need_file "$PS4DEPS/ryml/src/c4/yml/common.cpp"
need_file "$PS4DEPS/shaderc/libshaderc/include/shaderc/shaderc.h"

stage compile make -C "$ROOT/ps4" -f Makefile.ps4 -j"$JOBS" PGS=0 \
    PS4_SYSROOT="$PS4_SYSROOT" OPENORBIS="$OPENORBIS" \
    PS4DEPS="$PS4DEPS" OBJDIR="$BUILD/obj" all objects.txt
stage link-configure ps4_cmake --fresh -S "$ROOT/ps4/link" -B "$BUILD/link" -G Ninja \
    -DPS4_USE_KIT=ON -DPS4_PORT_DIR="$PS4_KIT" \
    -DPCSX2_OBJECTS_FILE="$ROOT/ps4/objects.txt" \
    -DPGS_LIBS_FILE="$BUILD/disabled-pgs.txt" \
    -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY
stage link cmake --build "$BUILD/link" --parallel "$JOBS"
need_file "$BUILD/link/pcsx2_eboot/eboot.bin"
echo "Experimental EBOOT: $BUILD/link/pcsx2_eboot/eboot.bin"
# No BIOS, game, copyrighted firmware or console upload in this workflow.

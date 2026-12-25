#!/bin/bash
# deadpool-nx for the Switch 2 (kaiHEN), start to finish, inside the image of switch2/docker/Dockerfile:
#
#   docker run --rm -it -v "<this folder>:/port" -v "<game folder>:/game:ro" deadpool-sw2 bash switch2/make.sh
#
# <game folder> holds your own extracted default.xex. It runs every stage that is not done yet and stops at the first
# error; run it again to go on. JOBS=n: how many files compile at once (default 3; each needs 2-3.5 GB of memory).
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT=$PWD
GAME=${GAME:-/game}
export JOBS=${JOBS:-3} PYTHON=${PYTHON:-/usr/bin/python3}
: "${DEVKITPRO:?run this inside the deadpool-sw2 image}" "${DRAKO3D:?}" "${UAM2:?}" "${UAM2RT_LIB:?}"
export DEVKITPRO DRAKO3D UAM2 UAM2RT_LIB REXSDK_DIR=$ROOT/sdk
say() { printf '\n=== %s\n' "$*"; }

[ -f "$GAME/default.xex" ] || { echo "No default.xex in $GAME (your own extracted Xbox 360 game)" >&2; exit 1; }
# A shell script checked out with Windows line endings does not run.
if grep -q $'\r' switch2/build.sh; then find switch2 -name '*.sh' -exec sed -i 's/\r$//' {} +; fi

say "1/5 host tools"
B=app/thirdparty/reblue-XenosRecomp/thirdparty/dxc-bin
if [ ! -x $B/bin/x64/dxc-linux ]; then
    mkdir -p $B/bin/x64 $B/lib/x64
    cp "${DXC_DIR:-/opt/dxc}/bin/dxc" $B/bin/x64/dxc-linux; cp "${DXC_DIR:-/opt/dxc}"/lib/*.so* $B/lib/x64/
fi
SC=out/deko3d_tools/spirv-cross-build
[ -f out/shaderkit-switch2/prefix/lib/libglslang.a ] && [ -x $SC/spirv-cross ] || {
    bash switch2/shaderkit/build.sh fetch
    cmake -S out/deko3d_tools/spirv-cross-src -B $SC -G Ninja -DCMAKE_BUILD_TYPE=Release -DSPIRV_CROSS_ENABLE_TESTS=OFF >/dev/null
    ninja -C $SC spirv-cross
    bash switch2/shaderkit/build.sh switch2
}
REXGLUE=$ROOT/sdk/out/linux-amd64/rexglue
if [ ! -x "$REXGLUE" ]; then
    cmake -S sdk -B out/host-sdk -G Ninja -DCMAKE_BUILD_TYPE=Release -DBLUR_HOST_NO_WAYLAND=ON \
        -DCMAKE_C_COMPILER=clang-20 -DCMAKE_CXX_COMPILER=clang++-20 \
        -DCMAKE_C_FLAGS=-march=x86-64-v2 -DCMAKE_CXX_FLAGS=-march=x86-64-v2
    ninja -C out/host-sdk rexglue
fi

say "2/5 the game's code to C++ (default.xex)"
mkdir -p game app/assets out
cmp -s "$GAME/default.xex" game/default.xex || { cp "$GAME/default.xex" game/default.xex; rm -f out/codegen.done; }
if [ ! -f out/codegen.done ]; then
    REXGLUE_DUMP_IMAGE=$ROOT/out/renut_image.bin "$REXGLUE" codegen app/renut_manifest.toml
    say "3/5 the post-codegen steps"
    "$PYTHON" tools/post_codegen.py
    touch out/codegen.done
fi
# The generated code must address memory through the Switch 2's fold, or it crashes on the console.
grep -q 'rex_phys_fold' app/generated/renut_pch.h || { echo "app/generated has no Switch 2 memory fold" >&2; exit 1; }

say "4/5 compile and link (the long one)"
bash switch2/build.sh
bash switch2/svc-audit.sh app/out/switch2/renut | tee out/svc-audit.txt || true
if grep 'NOT-ALLOWED' out/svc-audit.txt | grep -qv 'svcUnmapTransferMemory'; then
    echo "a system call kaiHEN does not allow was linked (out/svc-audit.txt): do not run this NRO" >&2; exit 1
fi

say "5/5 the SD card folder"
OUT=out/sd/switch/deadpool-nx-sw2
mkdir -p $OUT out/sd/deadpool-game; cp app/out/switch2/renut.nro $OUT/deadpool-sw2.nro
# the Homebrew Menu's entry, which installs the game from /deadpool-game and starts the program
cmake -S switch2/launcher -B out/launcher -G Ninja -DCMAKE_TOOLCHAIN_FILE="${DEVKITPRO:-/opt/devkitpro}/libounce/cmake/Switch2.cmake" >/dev/null
ninja -C out/launcher
cp out/launcher/deadpool-sw2.nro out/sd/switch/deadpool-sw2.nro
# The Homebrew Menu also lists the program's folder. It opens the .nro named like the folder, or else the only one in it,
# which was the program: without the game installed it closed after its intro. With this copy it opens the launcher.
cp out/launcher/deadpool-sw2.nro $OUT/deadpool-nx-sw2.nro
echo "Done: copy what is in out/sd to the root of the SD card, then add deko3d_glsl.bin (README.md, step 3)."

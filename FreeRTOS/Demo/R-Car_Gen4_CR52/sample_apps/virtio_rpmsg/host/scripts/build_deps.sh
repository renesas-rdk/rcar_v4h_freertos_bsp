#!/bin/sh
# Copyright (c) 2026 Renesas Electronics Corporation
# SPDX-License-Identifier: MIT
#
# Build libmetal and open-amp at the version the CR52 firmware pins and
# install them into a local staging prefix the Makefile can point at.
#
# The tag is not negotiable: the resource-table layout, the rpmsg header and
# the VIRTIO_DEV_* API must match the CR52 build, which pins v2024.10.0 in
# FreeRTOS/Demo/R-Car_Gen4_CR52/libraries/{libmetal,openamp}/CMakeLists.txt.
#
# Three modes, auto-detected in this order:
#
#   1. Yocto SDK      - OECORE_NATIVE_SYSROOT is set, i.e. you sourced
#                       environment-setup-aarch64-poky-linux.  Uses the SDK's
#                       OEToolchainConfig.cmake, which is the only thing that
#                       gets the sysroot, the tuning flags and the triplet
#                       right in one go.
#   2. Plain cross    - CROSS_COMPILE is set, e.g. aarch64-linux-gnu-
#   3. Native         - neither; builds for the host
#
# Usage:
#     . /opt/poky/<ver>/environment-setup-aarch64-poky-linux
#     ./scripts/build_deps.sh
#     make PREFIX=$PWD/out/sysroot/usr
#
# Environment knobs:
#     VERSION   open-amp / libmetal tag              (default v2024.10.0)
#     WORK      scratch + staging directory          (default ./out)
#     SHARED    1 to also build .so                  (default 0, static only)
#     JOBS      parallel build jobs

set -eu

VERSION="${VERSION:-v2024.10.0}"
WORK="${WORK:-$(pwd)/out}"
PREFIX="${PREFIX:-$WORK/sysroot/usr}"
SHARED="${SHARED:-0}"
CROSS_COMPILE="${CROSS_COMPILE:-}"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}"

command -v cmake >/dev/null 2>&1 || { echo "cmake not found" >&2; exit 1; }
command -v git   >/dev/null 2>&1 || { echo "git not found" >&2; exit 1; }

# Static by default so the binary copied to the target needs no .so alongside.
if [ "$SHARED" = "1" ]; then
    LIBTYPE="-DWITH_STATIC_LIB=ON -DWITH_SHARED_LIB=ON"
else
    LIBTYPE="-DWITH_STATIC_LIB=ON -DWITH_SHARED_LIB=OFF"
fi

TOOLCHAIN=""
MODE=""

if [ -n "${OECORE_NATIVE_SYSROOT:-}" ]; then
    MODE="Yocto SDK"
    OE_TC="$OECORE_NATIVE_SYSROOT/usr/share/cmake/OEToolchainConfig.cmake"
    if [ ! -f "$OE_TC" ]; then
        echo "error: $OE_TC not found." >&2
        echo "  The SDK is installed but has no cmake support." >&2
        echo "  Add 'cmake' to the SDK: TOOLCHAIN_HOST_TASK:append = \" nativesdk-cmake\"" >&2
        exit 1
    fi
    TOOLCHAIN="-DCMAKE_TOOLCHAIN_FILE=$OE_TC"

    # libmetal's Linux backend hard-requires libsysfs.  A stock R-Car SDK
    # often lacks it; say so now rather than 200 lines of cmake output later.
    if [ -n "${SDKTARGETSYSROOT:-}" ] &&
       ! ls "$SDKTARGETSYSROOT"/usr/include/sysfs/libsysfs.h >/dev/null 2>&1; then
        echo "WARNING: sysfs/libsysfs.h is not in $SDKTARGETSYSROOT." >&2
        echo "  libmetal will fail at 'find_package(LibSysFS REQUIRED)'." >&2
        echo "  Rebuild the SDK with:" >&2
        echo "    TOOLCHAIN_TARGET_TASK:append = \" sysfsutils-dev sysfsutils-staticdev\"" >&2
        echo "  Continuing anyway." >&2
    fi

elif [ -n "$CROSS_COMPILE" ]; then
    MODE="cross ($CROSS_COMPILE)"
    command -v "${CROSS_COMPILE}gcc" >/dev/null 2>&1 || {
        echo "error: ${CROSS_COMPILE}gcc not in PATH" >&2; exit 1; }
    TOOLCHAIN="-DCMAKE_SYSTEM_NAME=Linux \
        -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
        -DCMAKE_C_COMPILER=${CROSS_COMPILE}gcc \
        -DCMAKE_CXX_COMPILER=${CROSS_COMPILE}g++"
else
    MODE="native"
fi

echo "mode:    $MODE"
echo "version: $VERSION"
echo "prefix:  $PREFIX"
echo

mkdir -p "$WORK"
cd "$WORK"

clone() {
    if [ ! -d "$1" ]; then
        git clone --depth 1 --branch "$VERSION" "$2" "$1"
    fi
}

clone libmetal https://github.com/OpenAMP/libmetal.git
clone open-amp https://github.com/OpenAMP/open-amp.git

echo "=== libmetal $VERSION ==="
# shellcheck disable=SC2086
cmake -S libmetal -B build-libmetal \
    -DCMAKE_INSTALL_PREFIX="$PREFIX" \
    -DCMAKE_BUILD_TYPE=Release \
    -DWITH_DOC=OFF -DWITH_TESTS=OFF \
    $LIBTYPE $TOOLCHAIN
cmake --build build-libmetal -j "$JOBS"
cmake --install build-libmetal

# Resolve what actually got installed; the lib dir is libdir or lib64.
LIBMETAL_LIB=""
for d in "$PREFIX/lib" "$PREFIX/lib64" "$PREFIX/lib/"*; do
    if [ -f "$d/libmetal.a" ]; then LIBMETAL_LIB="$d/libmetal.a"; break; fi
    if [ -f "$d/libmetal.so" ]; then LIBMETAL_LIB="$d/libmetal.so"; break; fi
done
[ -n "$LIBMETAL_LIB" ] || { echo "error: libmetal did not install a library" >&2; exit 1; }

echo
echo "=== open-amp $VERSION ==="
# open-amp's FindLibmetal.cmake only searches CMAKE_FIND_ROOT_PATH, which the
# Yocto toolchain file pins to the SDK sysroot.  Our libmetal lives outside
# it, so hand the paths over explicitly instead of hoping find_library wins.
# WITH_APPS/WITH_PROXY off: the bundled demos assume a Xilinx platform layer.
# shellcheck disable=SC2086
cmake -S open-amp -B build-open-amp \
    -DCMAKE_INSTALL_PREFIX="$PREFIX" \
    -DCMAKE_BUILD_TYPE=Release \
    -DLIBMETAL_INCLUDE_DIR="$PREFIX/include" \
    -DLIBMETAL_LIB="$LIBMETAL_LIB" \
    -DWITH_APPS=OFF -DWITH_PROXY=OFF -DWITH_PROXY_APPS=OFF -DWITH_DOC=OFF \
    $LIBTYPE $TOOLCHAIN
cmake --build build-open-amp -j "$JOBS"
cmake --install build-open-amp

echo
echo "installed into $PREFIX"
echo "libmetal: $LIBMETAL_LIB"
echo
echo "now run:  make PREFIX=$PREFIX"

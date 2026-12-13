#!/bin/sh
# Cross-build the launcher with the AsteroidOS Qt 6 SDK (after packaging/sysroot.sh).
# Usage: packaging/build.sh SDK BUILDDIR   (SDK: where the toolchain installer put it)
# The libraries the feed packages link against are not in the sysroot; they are
# on the watch, so the link leaves their symbols unresolved.
set -eu
sdk=$(cd "$1" && pwd)
build=$2
src=$(cd "$(dirname "$0")/.." && pwd)
# shellcheck disable=SC1091 # the SDK's own script
. "$sdk/environment-setup-armv7vehf-neon-oe-linux-gnueabi"
t=$sdk/sysroots/armv7vehf-neon-oe-linux-gnueabi
mkdir -p "$build"
cmake -S "$src" -B "$build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr \
	-DCMAKE_TOOLCHAIN_FILE="$OECORE_NATIVE_SYSROOT/usr/share/cmake/OEToolchainConfig.cmake" \
	-DECM_DIR="$t/usr/share/ECM/cmake" -DAsteroidApp6_DIR="$t/usr/lib/cmake/asteroidapp6" \
	-DCMAKE_MODULE_PATH="$t/usr/share/asteroidapp/cmake" \
	-DQt6_DIR="$t/usr/lib/cmake/Qt6" -DQt6Core_DIR="$t/usr/lib/cmake/Qt6Core" \
	-DQT_HOST_PATH="$OECORE_NATIVE_SYSROOT/usr" \
	-DQt6LinguistTools_DIR="$OECORE_NATIVE_SYSROOT/usr/lib/cmake/Qt6LinguistTools" \
	-DCMAKE_EXE_LINKER_FLAGS="-Wl,--as-needed -Wl,--unresolved-symbols=ignore-in-shared-libs"
make -C "$build" -j"$(nproc)"

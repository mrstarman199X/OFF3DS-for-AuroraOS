#!/usr/bin/env bash
set -euo pipefail
PREFIX="$OFF_AURORA_PREFIX"
JOBS="$(nproc)"
export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig"
export PKG_CONFIG_LIBDIR="$PREFIX/lib/pkgconfig"
export PKG_CONFIG_SYSROOT_DIR=""
mkdir -p "$PREFIX"

clone_checkout() {
  local repo="$1" sha="$2" dst="$3"
  git clone --filter=blob:none "https://github.com/$repo.git" "$dst"
  git -C "$dst" checkout "$sha"
}

# zlib
clone_checkout madler/zlib a28e8d5acad59823917e4e556a87584a803ac15e /tmp/off-zlib
cmake -S /tmp/off-zlib -B /tmp/off-zlib-build \
  -DCMAKE_TOOLCHAIN_FILE="$GITHUB_WORKSPACE/tools/easyrpg-aurora/arm-toolchain.cmake" \
  -DCMAKE_INSTALL_PREFIX="$PREFIX" -DCMAKE_INSTALL_LIBDIR=lib \
  -DBUILD_SHARED_LIBS=OFF -DZLIB_BUILD_SHARED=OFF -DZLIB_BUILD_STATIC=ON -DZLIB_BUILD_TESTING=OFF
cmake --build /tmp/off-zlib-build --parallel "$JOBS"
cmake --install /tmp/off-zlib-build

# libpng
clone_checkout pnggroup/libpng 0fdef309cc33a24081943c2ae4096950426e0216 /tmp/off-libpng
cmake -S /tmp/off-libpng -B /tmp/off-libpng-build \
  -DCMAKE_TOOLCHAIN_FILE="$GITHUB_WORKSPACE/tools/easyrpg-aurora/arm-toolchain.cmake" \
  -DCMAKE_INSTALL_PREFIX="$PREFIX" -DCMAKE_INSTALL_LIBDIR=lib \
  -DCMAKE_PREFIX_PATH="$PREFIX" -DZLIB_ROOT="$PREFIX" \
  -DPNG_SHARED=OFF -DPNG_STATIC=ON -DPNG_TESTS=OFF -DPNG_TOOLS=OFF
cmake --build /tmp/off-libpng-build --parallel "$JOBS"
cmake --install /tmp/off-libpng-build

# fmt
clone_checkout fmtlib/fmt 7914b746bb826c605291868bee77d9c53b115b4e /tmp/off-fmt
cmake -S /tmp/off-fmt -B /tmp/off-fmt-build \
  -DCMAKE_TOOLCHAIN_FILE="$GITHUB_WORKSPACE/tools/easyrpg-aurora/arm-toolchain.cmake" \
  -DCMAKE_INSTALL_PREFIX="$PREFIX" -DCMAKE_INSTALL_LIBDIR=lib \
  -DBUILD_SHARED_LIBS=OFF -DFMT_TEST=OFF -DFMT_DOC=OFF
cmake --build /tmp/off-fmt-build --parallel "$JOBS"
cmake --install /tmp/off-fmt-build

# inih: liblcf only needs the small C parser. Build it as a static ARM library.
clone_checkout benhoyt/inih 18d8e283993c752731d31176241f9da136454789 /tmp/off-inih
arm-none-eabi-gcc -mcpu=arm946e-s -march=armv5te -marm -Os -ffunction-sections -fdata-sections \
  -I/tmp/off-inih -c /tmp/off-inih/ini.c -o /tmp/off-ini.o
mkdir -p "$PREFIX/include" "$PREFIX/lib/pkgconfig"
cp /tmp/off-inih/ini.h "$PREFIX/include/ini.h"
arm-none-eabi-ar rcs "$PREFIX/lib/libinih.a" /tmp/off-ini.o
cat > "$PREFIX/lib/pkgconfig/libinih.pc" <<PC
prefix=$PREFIX
includedir=\${prefix}/include
libdir=\${prefix}/lib
Name: libinih
Description: Small INI parser
Version: 1.0
Libs: -L\${libdir} -linih
Cflags: -I\${includedir}
PC

# Pixman has no required runtime services; build the generic ARM path only.
clone_checkout X11Libre/mirror.fdo.pixman b88b92e512a33a222e08352e87ff90a57d33c7b5 /tmp/off-pixman
# Pixman's bilinear pad helper must use the same fixed-width type as its
# out-parameters. On ARM EABI int32_t is typedef'd to long, not int.
sed -i \
  -e 's/int width1 = \*width, left_pad1, right_pad1;/int32_t width1 = *width, left_pad1, right_pad1;/' \
  -e 's/int width2 = \*width, left_pad2, right_pad2;/int32_t width2 = *width, left_pad2, right_pad2;/' \
  -e 's/repeat (pixman_repeat_t repeat, pixman_fixed_t \*c, int size)/repeat (pixman_repeat_t repeat, int *c, int size)/' \
  -e 's/repeat (PIXMAN_REPEAT_NORMAL, &vx,/repeat (PIXMAN_REPEAT_NORMAL, (int *)\&vx,/' \
  -e 's/repeat (PIXMAN_REPEAT_NORMAL, &vy,/repeat (PIXMAN_REPEAT_NORMAL, (int *)\&vy,/' \
  /tmp/off-pixman/pixman/pixman-inlines.h
grep -q 'int32_t width1 = \*width' /tmp/off-pixman/pixman/pixman-inlines.h
grep -q 'repeat (pixman_repeat_t repeat, int \*c, int size)' /tmp/off-pixman/pixman/pixman-inlines.h
grep -Fq '(int *)&vx' /tmp/off-pixman/pixman/pixman-inlines.h
cat > /tmp/off-pixman-cross.ini <<CROSS
[binaries]
c = 'arm-none-eabi-gcc'
ar = 'arm-none-eabi-ar'
strip = 'arm-none-eabi-strip'
pkgconfig = 'pkg-config'

[built-in options]
c_args = ['-mcpu=arm946e-s', '-march=armv5te', '-marm', '-mno-unaligned-access', '-Os', '-ffunction-sections', '-fdata-sections']

[properties]
needs_exe_wrapper = true

[host_machine]
system = 'none'
cpu_family = 'arm'
cpu = 'arm946e-s'
endian = 'little'
CROSS
meson setup /tmp/off-pixman-build /tmp/off-pixman \
  --cross-file /tmp/off-pixman-cross.ini \
  --prefix "$PREFIX" --libdir lib --default-library static \
  -Dtests=disabled -Ddemos=disabled -Dlibpng=disabled \
  -Dgtk=disabled -Dopenmp=disabled -Dtimers=false \
  -Dgnuplot=false -Darm-simd=disabled -Dneon=disabled \
  -Dgnu-inline-asm=disabled -Dtls=disabled
ninja -C /tmp/off-pixman-build
ninja -C /tmp/off-pixman-build install

echo "Cross-compiled dependency libraries:"
find "$PREFIX/lib" -maxdepth 2 -type f \( -name '*.a' -o -name '*.pc' \) -print

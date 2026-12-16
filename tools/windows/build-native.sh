#!/usr/bin/env sh
# SPDX-License-Identifier: MIT OR Apache-2.0
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
if [ "$#" -ne 1 ]; then
    echo "Usage: sh tools/windows/build-native.sh OUTPUT_DIR" >&2
    exit 2
fi
mkdir -p "$1"
OUT=$(CDPATH= cd -- "$1" && pwd)
if [ -e "$OUT/bin" ] || [ -e "$OUT/licenses" ]; then
    echo "Use a fresh native output directory" >&2
    exit 1
fi

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$WORK/packages" "$WORK/prefix"
while read -r digest package; do
    curl --fail --silent --show-error --location --retry 2 \
        "https://repo.msys2.org/mingw/mingw64/$package" -o "$WORK/packages/$package"
    (cd "$WORK/packages" && printf '%s  %s\n' "$digest" "$package" | sha256sum --check)
    tar --zstd -xf "$WORK/packages/$package" -C "$WORK/prefix" mingw64
done < "$ROOT/tools/windows/mingw64.sha256"

PREFIX="$WORK/prefix/mingw64"
SEVENZIP="$WORK/7zip"
CC=x86_64-w64-mingw32-gcc-posix
CXX=x86_64-w64-mingw32-g++-posix
JOBS=${TIGRZIP_BUILD_JOBS:-4}
git clone --quiet --depth 1 --branch 26.06 https://github.com/ip7z/7zip.git "$SEVENZIP"
if [ "$(git -C "$SEVENZIP" rev-parse HEAD)" != d3296e39e1f1f92c7b41c0c3848e65640428d42d ]; then
    echo "Unexpected 7-Zip revision" >&2
    exit 1
fi

# Only ZIP/7z use this library. RAR reading stays in libarchive.
SEVENZIP_BUNDLE="$SEVENZIP/CPP/7zip/Bundles/Format7zF"
make -C "$SEVENZIP_BUNDLE" -f makefile.gcc -j "$JOBS" \
    IS_MINGW=1 IS_X64=1 DISABLE_RAR=1 "CC=$CC" "CXX=$CXX" \
    RC=x86_64-w64-mingw32-windres 'CFLAGS_WARN_WALL=-Wall -Wextra'

sh "$ROOT/tools/build-release-deps.sh" "$WORK/deps" windows \
    -DCMAKE_SYSTEM_NAME=Windows "-DCMAKE_C_COMPILER=$CC" \
    "-DCMAKE_FIND_ROOT_PATH=$PREFIX" "-DCMAKE_PREFIX_PATH=$PREFIX" \
    -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY \
    -DENABLE_LIBXML2=OFF -DENABLE_EXPAT=OFF -DENABLE_PCREPOSIX=OFF -DENABLE_PCRE2POSIX=OFF
ARCHIVE="$WORK/deps/libarchive-windows-install"

mkdir -p "$OUT/bin" "$OUT/licenses/7zip"
cmake -S "$ROOT" -B "$WORK/backend" \
    -DCMAKE_SYSTEM_NAME=Windows "-DCMAKE_CXX_COMPILER=$CXX" \
    -DCMAKE_BUILD_TYPE=Release '-DCMAKE_SHARED_LINKER_FLAGS=-static-libgcc -static-libstdc++' \
    "-DTIGRZIP_OUTPUT_DIR=$OUT/bin" "-DTIGRZIP_7ZIP_SOURCE=$SEVENZIP" \
    "-DLibArchive_INCLUDE_DIR=$ARCHIVE/include" "-DLibArchive_LIBRARY=$ARCHIVE/lib/libarchive.dll.a" \
    "-DZSTD_INCLUDE_DIR=$PREFIX/include" "-DZSTD_LIBRARY=$PREFIX/lib/libzstd.dll.a"
cmake --build "$WORK/backend" --parallel "$JOBS"
cp "$ARCHIVE/bin/libarchive.dll" "$SEVENZIP_BUNDLE/_o/7z.dll" "$OUT/bin/"

for library in libb2-1.dll libbz2-1.dll libiconv-2.dll liblz4.dll liblzma-5.dll \
    libwinpthread-1.dll libz-1.dll libzstd.dll; do
    cp "$PREFIX/bin/$library" "$OUT/bin/"
done
cp "$WORK/deps/libarchive/COPYING" "$OUT/licenses/libarchive.txt"
cp "$SEVENZIP/DOC/License.txt" "$SEVENZIP/DOC/copying.txt" "$OUT/licenses/7zip/"
cp -R "$PREFIX/share/licenses/." "$OUT/licenses/"
for package in gcc-mingw-w64-x86-64-posix g++-mingw-w64-x86-64-posix; do
    if [ -r "/usr/share/doc/$package/copyright" ]; then
        cp "/usr/share/doc/$package/copyright" "$OUT/licenses/$package.txt"
    fi
done

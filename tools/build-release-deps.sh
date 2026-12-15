#!/usr/bin/env sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
if [ "$#" -lt 2 ]; then
    echo "Usage: sh tools/build-release-deps.sh WORK_DIR linux|windows [libarchive CMake options...]" >&2
    exit 2
fi
mkdir -p "$1"
WORK=$(CDPATH= cd -- "$1" && pwd)
TARGET=$2
shift 2
JOBS=${TIGRZIP_BUILD_JOBS:-4}

checkout_source() {
    url=$1
    tag=$2
    commit=$3
    source_dir=$4
    if [ ! -d "$source_dir/.git" ]; then
        git clone --depth 1 --branch "$tag" "$url" "$source_dir"
    fi
    if [ "$(git -C "$source_dir" rev-parse HEAD)" != "$commit" ]; then
        echo "Unexpected source revision in $source_dir" >&2
        exit 1
    fi
}

case "$TARGET" in
    linux)
        checkout_source https://github.com/zlib-ng/zlib-ng.git 2.3.3 \
            12731092979c6d07f42da27da673a9f6c7b13586 "$WORK/zlib-ng"
        cmake -S "$WORK/zlib-ng" -B "$WORK/zlib-ng-build" \
            -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$WORK/zlib-ng-install" \
            -DZLIB_COMPAT=ON -DBUILD_TESTING=OFF -DWITH_GTEST=OFF
        cmake --build "$WORK/zlib-ng-build" --parallel "$JOBS" --config Release
        cmake --install "$WORK/zlib-ng-build" --config Release
        set -- "-DZLIB_ROOT=$WORK/zlib-ng-install" "$@"
        ;;
    windows) ;;
    *) echo "Unknown dependency target: $TARGET" >&2; exit 2 ;;
esac

checkout_source https://github.com/libarchive/libarchive.git v3.8.11 \
    03036ffa409a2aa1c5bbad35be2202641a040fda "$WORK/libarchive"
PATCH="$ROOT/tools/patches/libarchive-zero-length-7z-stream.patch"
if git -C "$WORK/libarchive" apply --check "$PATCH"; then
    git -C "$WORK/libarchive" apply "$PATCH"
else
    git -C "$WORK/libarchive" apply --reverse --check "$PATCH"
fi

cmake -S "$WORK/libarchive" -B "$WORK/libarchive-$TARGET-build" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$WORK/libarchive-$TARGET-install" \
    -DENABLE_TEST=OFF -DENABLE_TAR=OFF -DENABLE_CPIO=OFF -DENABLE_CAT=OFF -DENABLE_UNZIP=OFF \
    -DENABLE_OPENSSL=OFF -DENABLE_MBEDTLS=OFF -DENABLE_NETTLE=OFF "$@"
cmake --build "$WORK/libarchive-$TARGET-build" --parallel "$JOBS" --config Release
cmake --install "$WORK/libarchive-$TARGET-build" --config Release

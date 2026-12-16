#!/usr/bin/env sh
set -eu
if [ "$#" -ne 2 ]; then
    echo "Usage: sh tools/build-7zip.sh SOURCE_DIR OUTPUT_DIR" >&2
    exit 2
fi
SOURCE=$1
OUTPUT=$2
REV=d3296e39e1f1f92c7b41c0c3848e65640428d42d
if [ ! -d "$SOURCE/.git" ]; then
    git clone --depth 1 --branch 26.06 https://github.com/ip7z/7zip.git "$SOURCE"
fi
if [ "$(git -C "$SOURCE" rev-parse HEAD)" != "$REV" ]; then
    echo "Expected pinned 7-Zip 26.06 source" >&2
    exit 1
fi
LIB="$SOURCE/CPP/7zip/Bundles/Format7zF"
make -C "$LIB" -f makefile.gcc -j "${TIGRZIP_BUILD_JOBS:-4}"
mkdir -p "$OUTPUT"
cp "$LIB/_o/7z.so" "$OUTPUT/"

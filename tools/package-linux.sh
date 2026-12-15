#!/usr/bin/env sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
if [ "$#" -ne 4 ]; then
    echo "Usage: sh tools/package-linux.sh BIN_DIR LIBARCHIVE_COPYING ZLIB_NG_LICENSE NEW_TARBALL" >&2
    exit 2
fi
if [ -e "$4" ] || [ -L "$4" ]; then
    echo "Package already exists: $4" >&2
    exit 1
fi
BIN=$1
ARCHIVE_NOTICE=$2
ZLIB_NOTICE=$3
TARBALL=$4
TEMP=$(mktemp -d)
trap 'rm -rf "$TEMP"' EXIT HUP INT TERM
NAME=tigrzip-linux-x64
STAGE="$TEMP/stage/$NAME"
mkdir -p "$STAGE/licenses" "$TEMP/check"
for artifact in tigrzip run.sh libtigrzip_backend.so libarchive.so.13 libz.so.1; do
    cp -L "$BIN/$artifact" "$STAGE/$artifact"
done
chmod 755 "$STAGE/tigrzip" "$STAGE/run.sh"
cp "$ROOT/docs/QUICKSTART.md" "$STAGE/README.md"
cp "$ROOT/THIRD_PARTY_NOTICES" "$STAGE/"
cp "$ROOT/LICENSE-MIT" "$ROOT/LICENSE-APACHE" "$STAGE/licenses/"
cp "$ROOT/vendor/zpaq/COPYING" "$STAGE/licenses/libzpaq.txt"
cp "$ARCHIVE_NOTICE" "$STAGE/licenses/libarchive.txt"
cp "$ZLIB_NOTICE" "$STAGE/licenses/zlib-ng.txt"
tar -czf "$TEMP/package.tar.gz" -C "$TEMP/stage" "$NAME"
tar -xzf "$TEMP/package.tar.gz" -C "$TEMP/check"
sh "$ROOT/tests/smoke.sh" "$TEMP/check/$NAME/run.sh"
cp -n "$TEMP/package.tar.gz" "$TARBALL"

#!/usr/bin/env sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
if [ "$#" -lt 5 ] || [ "$#" -gt 6 ]; then
    echo "Usage: sh tools/package-linux.sh BIN_DIR LIBARCHIVE_COPYING ZLIB_NG_LICENSE SEVENZIP_DOC_DIR NEW_TARBALL [7zz]" >&2
    exit 2
fi
if [ -e "$5" ] || [ -L "$5" ]; then
    echo "Package already exists: $5" >&2
    exit 1
fi
BIN=$1
ARCHIVE_NOTICE=$2
ZLIB_NOTICE=$3
SEVENZIP_NOTICES=$4
TARBALL=$5
TEMP=$(mktemp -d)
trap 'rm -rf "$TEMP"' EXIT HUP INT TERM
NAME=tigrzip-linux-x64
STAGE="$TEMP/stage/$NAME"
mkdir -p "$STAGE/licenses/7zip" "$TEMP/check"
for artifact in tigrzip run.sh libtigrzip_backend.so libarchive.so.13 libz.so.1 7z.so; do
    cp -L "$BIN/$artifact" "$STAGE/$artifact"
done
chmod 755 "$STAGE/tigrzip" "$STAGE/run.sh"
cp "$ROOT/docs/QUICKSTART.md" "$STAGE/README.md"
cp "$ROOT/THIRD_PARTY_NOTICES" "$STAGE/"
cp "$ROOT/LICENSE-MIT" "$ROOT/LICENSE-APACHE" "$STAGE/licenses/"
cp "$ROOT/vendor/zpaq/COPYING" "$STAGE/licenses/libzpaq.txt"
cp "$ARCHIVE_NOTICE" "$STAGE/licenses/libarchive.txt"
cp "$ZLIB_NOTICE" "$STAGE/licenses/zlib-ng.txt"
for notice in License.txt copying.txt unRarLicense.txt; do
    cp "$SEVENZIP_NOTICES/$notice" "$STAGE/licenses/7zip/"
done
tar -czf "$TEMP/package.tar.gz" -C "$TEMP/stage" "$NAME"
tar -xzf "$TEMP/package.tar.gz" -C "$TEMP/check"
sh "$ROOT/tests/smoke.sh" "$TEMP/check/$NAME/run.sh"
if [ "$#" -eq 6 ]; then
    python3 "$ROOT/tests/advanced.py" "$TEMP/check/$NAME/run.sh" --reference "$6"
else
    python3 "$ROOT/tests/advanced.py" "$TEMP/check/$NAME/run.sh"
fi
cp -n "$TEMP/package.tar.gz" "$TARBALL"

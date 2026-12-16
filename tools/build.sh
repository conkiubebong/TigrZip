#!/usr/bin/env sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"
DAOMAI=${DAOMAI:-$(command -v daomai)}
DAOMAI=$(realpath "$DAOMAI" 2>/dev/null || printf '%s' "$DAOMAI")
TIGR_HOME=${TIGR_HOME:-$(dirname "$DAOMAI")}
case "$(uname -s):$(uname -m)" in
 Linux:x86_64) TARGET=linux-x64; LIB=libtigrzip_backend.so;;
 Darwin:x86_64) TARGET=macos-x64; LIB=libtigrzip_backend.dylib;;
 Darwin:arm64) TARGET=macos-arm64; LIB=libtigrzip_backend.dylib;;
 *) echo "No configured target for this host architecture"; exit 1;;
esac
OUT="$ROOT/dist/$TARGET"
GEN="$ROOT/build/$TARGET/tigr"
mkdir -p "$OUT" "$GEN"
# Keep accepting the historical CLI-only flag. All Unix builds are CLI-only.
if [ "${1:-}" = --cli-only ]; then shift; fi
if [ "$TARGET" = linux-x64 ]; then
    SEVENZIP_SOURCE=${TIGRZIP_7ZIP_SOURCE:-"$ROOT/build/$TARGET/7zip"}
    sh "$ROOT/tools/build-7zip.sh" "$SEVENZIP_SOURCE" "$OUT"
    set -- "-DTIGRZIP_7ZIP_SOURCE=$SEVENZIP_SOURCE" "$@"
fi
cmake -S "$ROOT" -B "$ROOT/build/$TARGET/native" -DCMAKE_BUILD_TYPE=Release -DTIGRZIP_OUTPUT_DIR="$OUT" ${CMAKE_EXTRA_ARGS:-} "$@"
cmake --build "$ROOT/build/$TARGET/native" --config Release --parallel
cp main.tg core/core.tg "$GEN/"
sed "s|@LIB@|$LIB|g" core/ffi.tg.in > "$GEN/ffi.tg"
"$DAOMAI" build "$GEN/main.tg" --path "$TIGR_HOME" --path "$ROOT/modules" --target "$TARGET" --release -o "$OUT/tigrzip"
echo "DaoMaiUI GUI is Windows x64 only; build it with tools/build.ps1."
cp assets/icon.png "$OUT/"
cp tools/run.sh "$OUT/run.sh"
chmod +x "$OUT/run.sh"
echo "Built $OUT"

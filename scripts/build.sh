#!/usr/bin/env sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"
DAOMAI=${DAOMAI:-$(command -v daomai)}
DAOMAI=$(realpath "$DAOMAI" 2>/dev/null || printf '%s' "$DAOMAI")
TIGR_HOME=${TIGR_HOME:-$(dirname "$DAOMAI")}
case "$(uname -s):$(uname -m)" in
 Linux:x86_64) TARGET=linux-x64; LIB=libtigrzip_backend.so; TCL=${TIGRZIP_TCL:-libtcl8.6.so}; TK=${TIGRZIP_TK:-libtk8.6.so};;
 Darwin:x86_64) TARGET=macos-x64; LIB=libtigrzip_backend.dylib; TCL=${TIGRZIP_TCL:-libtcl8.6.dylib}; TK=${TIGRZIP_TK:-libtk8.6.dylib};;
 Darwin:arm64) TARGET=macos-arm64; LIB=libtigrzip_backend.dylib; TCL=${TIGRZIP_TCL:-libtcl8.6.dylib}; TK=${TIGRZIP_TK:-libtk8.6.dylib};;
 *) echo "No configured target for this host architecture"; exit 1;;
esac
OUT="$ROOT/dist/$TARGET"
GEN="$ROOT/build/$TARGET/tigr"
mkdir -p "$OUT" "$GEN"
cmake -S "$ROOT" -B "$ROOT/build/$TARGET/native" -DCMAKE_BUILD_TYPE=Release -DTIGRZIP_OUTPUT_DIR="$OUT" ${CMAKE_EXTRA_ARGS:-}
cmake --build "$ROOT/build/$TARGET/native" --config Release --parallel
cp src/main.tg src/core.tg src/gui.tg "$GEN/"
sed "s|@LIB@|$LIB|g" src/ffi.tg.in > "$GEN/ffi.tg"
sed -e "s|@TCL@|$TCL|g" -e "s|@TK@|$TK|g" src/tkffi.tg.in > "$GEN/tkffi.tg"
"$DAOMAI" build "$GEN/main.tg" --path "$TIGR_HOME" --target "$TARGET" --release -o "$OUT/tigrzip"
if [ "${1:-}" != --cli-only ]; then
 "$DAOMAI" build "$GEN/gui.tg" --path "$TIGR_HOME" --target "$TARGET" --release -o "$OUT/tigrzip-gui"
fi
cp assets/icon.png "$OUT/"
cp scripts/run.sh "$OUT/run.sh"
chmod +x "$OUT/run.sh"
echo "Built $OUT"

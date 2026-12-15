#!/usr/bin/env bash
# Compare actual archive byte size + elapsed wall time on the same input.
# Optional RAR5 baseline: set RAR=/absolute/path/to/rar (not bundled).
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
BIN=${TIGRZIP_BIN:-"$ROOT/dist/linux-x64/run.sh"}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT HUP INT TERM
mkdir -p "$T/corpus"
cp "$ROOT/vendor/zpaq/libzpaq.h" "$T/corpus/"
cp "$ROOT/core/core.tg" "$ROOT/main.tg" "$T/corpus/"
cd "$T"
printf 'Corpus bytes: '
wc -c corpus/* | tail -1
for mode in zstd zpaq tc1; do
 echo "--- $mode ---"
 time "$BIN" add "$mode.tzip" --codec "$mode" --level 7 corpus
 wc -c "$mode.tzip"
 time "$BIN" extract "$mode.tzip" -o "decoded-$mode"
 diff -r corpus "decoded-$mode/corpus"
done
echo "--- 7z ---"
time "$BIN" add standard.7z corpus
wc -c standard.7z
"$BIN" extract standard.7z -o decoded-7z
diff -r corpus decoded-7z/corpus
if [ -n "${RAR:-}" ]; then
 echo "--- RAR5 (user-supplied binary) ---"
 time "$RAR" a -ma5 -m5 baseline.rar corpus
 wc -c baseline.rar
else
 echo "RAR5 encoder not available; no RAR5 compression superiority claim."
fi

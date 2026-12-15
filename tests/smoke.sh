#!/usr/bin/env sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BIN=${1:-"$ROOT/dist/linux-x64/run.sh"}
BIN=$(realpath "$BIN")
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT HUP INT TERM
mkdir -p "$T/source/sub" "$T/source/empty"
printf 'TigrZip native lossless test\n' > "$T/source/sub/hello.txt"
printf 'UTF-8 path and content\n' > "$T/source/sub/tiếng Việt.txt"
dd if=/dev/zero of="$T/source/zero.bin" bs=4096 count=2 2>/dev/null
cp "$T/source/sub/hello.txt" "$T/source/duplicate.txt"
: > "$T/source/empty.txt"
cd "$T"
for codec in store zstd zpaq tc1; do
 "$BIN" add "$codec.tzip" --codec "$codec" --level 7 source
 "$BIN" list "$codec.tzip"
 "$BIN" test "$codec.tzip"
 "$BIN" extract "$codec.tzip" -o "out-$codec"
 diff -r source "out-$codec/source"
done
for format in zip 7z tar tar.gz tgz; do
 "$BIN" add "archive.$format" source
 "$BIN" test "archive.$format"
 "$BIN" extract "archive.$format" -o "out-$format"
 diff -r source "out-$format/source"
done
"$BIN" test "$ROOT/tests/fixtures/rar4-store.rar"
"$BIN" extract "$ROOT/tests/fixtures/rar4-store.rar" -o rar4
grep 'TigrZip RAR4' rar4/hello.txt
"$BIN" test "$ROOT/tests/fixtures/rar5-compressed.rar"
"$BIN" extract "$ROOT/tests/fixtures/rar5-compressed.rar" -o rar5
[ "$(wc -c < rar5/test.bin | tr -d ' ')" = 1200 ]
if "$BIN" test "$ROOT/tests/fixtures/rar4-compressed.rar"; then
 echo "Expected rejection of unsupported link entries"; exit 1
fi
cp zpaq.tzip corrupt.tzip
# Modify stored hash without changing file size.
printf '\001' | dd of=corrupt.tzip bs=1 seek=32 conv=notrunc 2>/dev/null
if "$BIN" test corrupt.tzip; then echo "Expected hash failure"; exit 1; fi
if "$BIN" extract zpaq.tzip -o out-zpaq; then echo "Expected existing-destination failure"; exit 1; fi
if "$BIN" add zpaq.tzip source; then echo "Expected existing-archive failure"; exit 1; fi
echo "PASS: lossless TZIP (4 modes), ZIP/7Z/TAR/TAR.GZ/TGZ, UTF-8 paths, RAR4 STORE, RAR5 compressed, link rejection, corrupt digest, no overwrite"

# TigrZip 0.2.0 — Native Tigr edition

![TigrZip](assets/branding/TigrZip-banner.png)

The CLI, TZIP header, archive policy, codec selection, and Windows GUI are written in Tigr and built with DaoMai 0.2.13. The C++ adapter uses libarchive, Zstandard, and the upstream libzpaq. The compact DaoMaiUI window opens, lists, verifies, creates, and extracts archives. Running TigrZip requires no Python runtime.

Original application code: MIT OR Apache-2.0. Dependencies retain their own licenses.

## Run a release

Extract the package for your platform and keep the companion libraries beside the executables. On Windows, open `tigrzip-gui.exe` for the archive manager or use `tigrzip.exe` in PowerShell. On Linux, use the launcher from a terminal.

    ./run.sh --version
    ./run.sh add project.tzip --codec zpaq --level 5 ./project
    ./run.sh list project.tzip
    ./run.sh test project.tzip
    ./run.sh extract project.tzip -o restored

See the [release downloads](https://github.com/conkiubebong/TigrZip/releases) and [quick start](docs/QUICKSTART.md) for system requirements.

## Codecs and features

| Mode | Implementation |
|---|---|
| store | Solid TAR uncompressed |
| zstd | Streaming Zstandard |
| zpaq | Genuine libzpaq 7.15, level 1–5 |
| tc1 | Tigr chooses smallest of STORE, Zstd; at level 7+ includes ZPAQ 5 |
| ZIP / 7z / TAR / TAR.GZ | Native libarchive writer |

    tigrzip add archive.tzip --codec tc1 --level 9 folder1 file2
    tigrzip add archive.7z folder1
    tigrzip extract archive.rar -o extracted

TZIP v2 is a 64-byte header plus compressed solid TAR stream, not the standalone journaling ZPAQ archive format. Incompatible with the previous Python TZIP v1 prototype. No append/update/delete, passwords, encryption or split volumes. TC1 is adaptive selection, not a novel entropy coder. No universal RAR5 ratio claim.

## Build

Read [build guide](docs/BUILD.md), [format](docs/FORMAT.md), [verification](docs/VERIFICATION.md), [security](docs/SECURITY.md), and [Vietnamese README](README_VI.md).

## Platform status

| Target | Evidence |
|---|---|
| Linux x64 | Native CLI exercised on Debian 13 under WSL2 with codec, Unicode filename, format, and RAR fixture tests. |
| Windows x64 | Native CLI exercised with the same format families and Unicode filenames. The GUI is checked with hidden DaoMaiUI mouse clicks. |
| macOS Intel / Apple Silicon | Target scripts included, but compiler 0.2.13 blocks custom dylib FFI/indirect calls; not supported yet. |
| Android / iOS | Not supported. |

## Source layout

- core/core.tg: TZIP v2 metadata, selection, archive orchestration, verification
- main.tg: CLI entry point
- app/gui.tg: DaoMaiUI application logic and interaction loop
- core/ffi.tg.in: native archive API declarations
- native_logic/bridge.cpp: file and libarchive/libzpaq/Zstd adapter
- vendor/zpaq/: genuine upstream source and notices
- assets/: PNG/ICO/ICNS original brand identity
- tests/: shell smoke test and independent RAR fixtures
- tools/benchmarks/: reproducible compression benchmarks
- tools/: target-native builds and runner
- dist/: generated build output, ignored by Git

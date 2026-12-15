# TigrZip 0.2.0 — Native Tigr edition

![TigrZip](assets/branding/TigrZip-banner.png)

No Python runtime or Python source. The CLI, TZIP header, archive policy, codec selection, and GUI application logic are written in Tigr (.tg), built by official DaoMai 0.2.13. The complete native adapter is C++ and incorporates the genuine upstream libzpaq. Standard archive compatibility uses libarchive. The GUI uses the installed `tigr_daomaiui` module and its native Win32 back end.

Original application code: MIT OR Apache-2.0. Dependencies retain their own licenses.

## Run verified Linux x64 build

    chmod +x dist/linux-x64/run.sh dist/linux-x64/tigrzip
    dist/linux-x64/run.sh --version
    dist/linux-x64/run.sh add project.tzip --codec zpaq --level 5 ./project
    dist/linux-x64/run.sh list project.tzip
    dist/linux-x64/run.sh test project.tzip
    dist/linux-x64/run.sh extract project.tzip -o restored

The packaged Linux adapter needs system libarchive, Zstd, libc and C++ libraries. The DaoMaiUI GUI is built for Windows x64 with `tools/build.ps1`.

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
| Linux x64 | Native CLI/adapter previously verified with real ZPAQ and compressed RAR5; rerun is blocked here by missing `libarchive.so.13`. |
| Windows x64 | CLI and DaoMaiUI GUI compile gates pass with DaoMai 0.2.13; native DLL/runtime still requires the Windows dependency toolchain for live verification. |
| Windows x64 | CLI and GUI cross-compiled to PE with DaoMai 0.2.13; native DLL build and runtime not tested on Windows. |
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
- tools/benchmarks/: measured compression results
- tools/: target-native builds and runner
- dist/: generated build output, ignored by Git

No proprietary WinRAR or 7-Zip-zstd implementation is copied.

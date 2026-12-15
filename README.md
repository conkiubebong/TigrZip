# TigrZip 0.2.0 — Native Tigr edition

![TigrZip](branding/TigrZip-banner.png)

No Python runtime or Python source. The CLI, TZIP header, archive policy, codec selection, and GUI application logic are written in Tigr (.tg), built by official DaoMai 0.2.13. The complete native adapter is C++ and incorporates the genuine upstream libzpaq. Standard archive compatibility uses libarchive. Zstandard and Tcl/Tk are separately installed system libraries. The GUI defines its Tk widget layout in Tigr; this is not DaoMaiUI.

Original application code: MIT OR Apache-2.0. Dependencies retain their own licenses.

## Run verified Linux x64 build

    chmod +x dist/linux-x64/run.sh dist/linux-x64/tigrzip dist/linux-x64/tigrzip-gui
    dist/linux-x64/run.sh --version
    dist/linux-x64/run.sh add project.tzip --codec zpaq --level 5 ./project
    dist/linux-x64/run.sh list project.tzip
    dist/linux-x64/run.sh test project.tzip
    dist/linux-x64/run.sh extract project.tzip -o restored
    dist/linux-x64/run.sh gui

The packaged Linux adapter needs system libarchive, Zstd, libc and C++ libraries; GUI requires Tcl/Tk 8.6 and a display. Build on your distribution if binary loading fails.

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
| Linux x64 | Native CLI/adapter built and tested, including real ZPAQ and compressed RAR5. GUI cross-platform Tk code compiled; no live graphical display. |
| Windows x64 | CLI and GUI cross-compiled to PE with DaoMai 0.2.13; native DLL build and runtime not tested on Windows. |
| macOS Intel / Apple Silicon | Target scripts included, but compiler 0.2.13 blocks custom dylib FFI/indirect calls; not supported yet. |
| Android / iOS | Not supported. |

## Source layout

- src/core.tg: TZIP v2 metadata, selection, archive orchestration, verification
- src/main.tg: CLI
- src/gui.tg: GUI application logic and Tk widget layout
- src/ffi.tg.in, src/tkffi.tg.in: per-target native API declarations
- native/bridge.cpp: file and libarchive/libzpaq/Zstd adapter
- vendor/zpaq/: genuine upstream source and notices
- assets/, branding/: PNG/ICO/ICNS original brand identity
- tests/: shell smoke test and independent RAR fixtures
- benchmarks/: measured compression results
- scripts/: target-native builds
- dist/linux-x64/: tested Linux CLI and adapter, compiled but not live-tested GUI

No proprietary WinRAR or 7-Zip-zstd implementation is copied.

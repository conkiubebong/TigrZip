# TigrZip 0.3.0

![TigrZip](assets/branding/TigrZip-banner.png)

TigrZip is a native archive tool with a compact red-and-white DaoMaiUI window for Windows and a CLI for Windows and Linux. Both use the same Tigr archive core and native libraries. Python is used for release tests and benchmarks.

Original application code: MIT OR Apache-2.0. Dependencies retain their own licenses.

## Run a release

On Windows x64, run [TigrZip Setup](https://github.com/conkiubebong/TigrZip/releases/download/v0.3.0/TigrZip-v0.3.0-windows-x64-Setup.exe) and open **TigrZip** from the Start menu. Setup installs for the current user. Windows Settings lists TigrZip under installed apps for removal.

For portable use, extract the package and keep the companion libraries beside the executables. On Windows, open `tigrzip-gui.exe` for the archive manager or use `tigrzip.exe` in PowerShell. On Linux, use the launcher from a terminal.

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
| ZIP / 7z | libarchive for small plain archives, 7-Zip 26.06 for encryption, editing and multithreading |
| TAR / TAR.GZ | Native libarchive writer |

    tigrzip add archive.tzip --codec tc1 --level 9 folder1 file2
    tigrzip add archive.7z --password-file key.txt --encrypt-names --split 100M folder1
    tigrzip test archive.7z.001 --password-file key.txt
    tigrzip cat archive.zip path/to/notes.txt
    tigrzip update archive.zip new-file.txt
    tigrzip replace archive.zip path/to/notes.txt revised.txt
    tigrzip delete archive.zip path/to/old-file.txt
    tigrzip extract archive.rar -o extracted

ZIP and 7z support AES‑256 passwords, numbered volumes, and automatically selected thread counts. Open the `.001` volume with the other parts in the same folder. Single-volume ZIP and 7z support adding, replacing and deleting entries in place. The Windows preview can read and edit UTF‑8 text up to 256 KiB inside those archives. The CLI streams an entry with `cat`.

TZIP v2 uses a 64-byte header and a compressed solid TAR stream. It requires archives in the v2 format. TAR and TAR.GZ support creation and extraction, and RAR support is read-only.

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
- native_logic/: file adapter, libarchive/libzpaq/Zstd integration and the 7-Zip SDK adapter
- vendor/zpaq/: genuine upstream source and notices
- assets/: PNG/ICO/ICNS original brand identity
- tests/: format smoke tests, 7-Zip interoperability, hidden GUI input, and RAR fixtures
- tools/benchmarks/: reproducible compression benchmarks
- tools/: target-native builds and runner
- dist/: generated build output, ignored by Git

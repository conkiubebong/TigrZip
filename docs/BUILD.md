# Build guide

Requires official DaoMai v0.2.13 with rt/ beside the compiler, a C++17 compiler, CMake >=3.18, and libarchive and Zstd development libraries. The vendored libzpaq source is compiled with NOJIT for portability. Python 3 is used by the optional Ouch benchmark.

## Linux x64

    sudo apt install build-essential cmake libarchive-dev libzstd-dev
    export DAOMAI=/absolute/path/to/daomai
    tools/build.sh
    tests/smoke.sh

Set TIGR_HOME to the portable compiler folder if rt/ lookup fails. The Linux script builds the CLI; the DaoMaiUI Win32 GUI is built on Windows with `tools/build.ps1`.

## Windows x64

Install Visual Studio C++ Build Tools (Desktop C++), CMake and vcpkg. Install dependencies:

    vcpkg install libarchive:x64-windows zstd:x64-windows

For the GUI, install the modules from the repository root. The tested versions and artifact checksums are recorded in `tigr.modules.lock`.

    daomai install tigr_daomaiui
    daomai install tigr_dialog
    daomai install tigr_win32

Run in PowerShell:

    .\tools\build.ps1 -DaoMai "C:\Tigr\daomai.exe" -TigrHome "C:\Tigr" -VcpkgToolchain "C:\vcpkg\scripts\buildsystems\vcpkg.cmake"
    .\dist\windows-x64\tigrzip.exe --version
    .\tests\windows-smoke.ps1 -Gui .\dist\windows-x64\tigrzip-gui.exe

Put libarchive, Zstd and their transitive DLLs beside tigrzip_backend.dll or on PATH. The optional GUI test sends synthetic pointer moves and clicks through the same DaoMaiUI frame used by the Win32 window. It runs without opening a window. Pass `-Snapshot path.ppm` to retain the rendered archive view.

## macOS: compiler blocker

The C++ bridge is portable C++17. Intended target build logic is included in tools/build.sh. Compiler 0.2.13 rejects custom dylib direct calls on macOS x64 and ARM64 and rejects tested indirect fallback. Native macOS builds require a compiler fix. Do not advertise working macOS yet.

## Release dependencies

Build libarchive 3.8.11 with the repository's patch for 7z archives that
encode empty files as separate streams. The Linux script also builds
zlib-ng 2.3.3 in zlib compatibility mode, as used by the Ouch benchmark.
Install development packages for the archive formats before building
(`liblzma-dev libbz2-dev liblz4-dev libzstd-dev` on Debian).

    sh tools/build-release-deps.sh "$PWD/work/deps" linux
    sh tools/build.sh \
        "-DLibArchive_INCLUDE_DIR=$PWD/work/deps/libarchive-linux-install/include" \
        "-DLibArchive_LIBRARY=$PWD/work/deps/libarchive-linux-install/lib/libarchive.so"
    cp -L work/deps/libarchive-linux-install/lib/libarchive.so.13 dist/linux-x64/
    cp -L work/deps/zlib-ng-install/lib/libz.so.1 dist/linux-x64/
    sh tests/smoke.sh

The same dependency script accepts `windows` and forwards additional options
to libarchive's CMake configure step. Pass your Windows toolchain and library
prefix for Zlib, Zstd, XZ, BZip2, and any optional libarchive dependencies.
Package the resulting patched archive DLL alongside the TigrZip backend.

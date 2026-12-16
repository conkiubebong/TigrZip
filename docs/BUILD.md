# Build guide

Requires official DaoMai v0.2.13 with `rt/` beside the compiler, Git, a C++17 compiler, CMake 3.18 or later, and the libarchive and Zstd development libraries. The Linux build compiles the pinned 7-Zip 26.06 companion. The release packagers use Python 3 to run the compatibility tests.

## Linux x64

    sudo apt install build-essential cmake libarchive-dev libzstd-dev
    export DAOMAI=/absolute/path/to/daomai
    tools/build.sh
    tests/smoke.sh
    python3 tests/advanced.py dist/linux-x64/run.sh

Set TIGR_HOME to the portable compiler folder if rt/ lookup fails. The Linux script builds the CLI; the DaoMaiUI Win32 GUI is built on Windows with `tools/build.ps1`.

## Windows x64

Install Visual Studio C++ Build Tools (Desktop C++), CMake and vcpkg. Install dependencies:

    vcpkg install libarchive:x64-windows zstd:x64-windows

For the GUI, install the modules from the repository root. The tested versions and artifact checksums are recorded in `tigr.modules.lock`.

    daomai install tigr_daomaiui
    daomai install tigr_dialog
    daomai install tigr_win32

Use the full `7z.dll` from the [7-Zip 26.06 x64 release](https://github.com/ip7z/7zip/releases/tag/26.06). The script looks in the standard Program Files installation by default. Supply `-SevenZipDll` for another location.

    .\tools\build.ps1 -DaoMai "C:\Tigr\daomai.exe" -TigrHome "C:\Tigr" -VcpkgToolchain "C:\vcpkg\scripts\buildsystems\vcpkg.cmake" -SevenZipDll "C:\Program Files\7-Zip\7z.dll"
    .\dist\windows-x64\tigrzip.exe --version
    .\tests\windows-smoke.ps1 -Gui .\dist\windows-x64\tigrzip-gui.exe
    python tests/advanced.py dist/windows-x64/tigrzip.exe

Put libarchive, Zstd and their transitive DLLs beside tigrzip_backend.dll or on PATH. The optional GUI test sends synthetic pointer moves and clicks through the same DaoMaiUI frame used by the Win32 window. It runs without opening a window. Pass `-Snapshot path.ppm` to retain the rendered archive view.

## Windows x64 Setup

Build the installer with NSIS 3.13 and the matching Windows release ZIP. Supply the ZIP SHA-256 published with the release. The builder embeds the ZIP contents and generates the list of installer-owned paths to remove. Setup defaults to `%LOCALAPPDATA%\Programs\TigrZip` and creates a Start menu shortcut and a current-user uninstall entry. [NSIS downloads](https://nsis.sourceforge.io/Download)

```powershell
$zip = '.\tigrzip-v0.3.0-windows-x64.zip'
$setup = '.\TigrZip-v0.3.0-windows-x64-Setup.exe'
$sha256 = 'cebc0cfd4953086acbfc2eb6db1b8d82f7ae56af513156d609cc8a3be5d866d8'
.\tools\package-windows-setup.ps1 -PortableZip $zip -Sha256 $sha256 -Version 0.3.0 -Output $setup
.\tests\windows-setup.ps1 -Setup $setup -PortableZip $zip -Version 0.3.0
```

Run the lifecycle test with a clean Windows account. It uses a temporary install path with spaces and Vietnamese characters, checks the installed files against the ZIP, opens and closes the native GUI, and runs the CLI and hidden GUI smoke tests. It then reinstalls and verifies that uninstall removes the registered application, shortcut and installer-owned files while retaining a user-owned file.

The [Windows x64 Setup workflow](../.github/workflows/windows-setup.yml) builds this installer from source using GitHub-hosted runners. Signed publishing uses the [SignPath configuration and enrollment process](SIGNPATH.md).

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
Package the resulting patched archive DLL alongside the TigrZip backend and the 7-Zip companion. The release packagers run the old-format smoke tests and the ZIP/7z feature suite after extracting the package into a clean directory. To check interoperability, pass the path of the official CLI as the final argument to `tools/package-linux.sh` or through `-SevenZipReference` to `tools/package-windows.ps1`.

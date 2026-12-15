# TigrZip 0.2.0

Extract the entire package into a folder. Keep its libraries next to the executables.

On Windows x64, open `tigrzip-gui.exe` or run `.\tigrzip.exe --help` in PowerShell.

On Linux x64, the CLI requires glibc 2.38 or newer plus the system C++, Zstandard, XZ, Bzip2, LZ4, and ACL libraries. The release was tested on Debian 13. Install runtime dependencies with your package manager. On Debian 13, the corresponding packages are `libstdc++6 libzstd1 liblzma5 libbz2-1.0 liblz4-1 libacl1`.

    ./run.sh --help
    ./run.sh add example.zip example-folder
    ./run.sh test example.zip
    ./run.sh extract example.zip -o restored

TigrZip creates TZIP, ZIP, 7z, TAR, and TAR.GZ/TGZ. The RAR reader was tested on RAR4 STORE and compressed RAR5. Extraction requires a new destination folder.

Source, documentation, release checksums, and benchmark results are available in the [TigrZip repository](https://github.com/conkiubebong/TigrZip).

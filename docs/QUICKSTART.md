# TigrZip 0.3.0

Extract the entire package into a folder. Keep its libraries next to the executables.

On Windows x64, open `tigrzip-gui.exe` or run `.\tigrzip.exe --help` in PowerShell.

On Linux x64, the CLI requires glibc 2.38 or newer plus the system C++, Zstandard, XZ, Bzip2, LZ4, and ACL libraries. The release was tested on Debian 13. Install runtime dependencies with your package manager. On Debian 13, the corresponding packages are `libstdc++6 libzstd1 liblzma5 libbz2-1.0 liblz4-1 libacl1`.

    ./run.sh --help
    ./run.sh add example.zip example-folder
    ./run.sh test example.zip
    ./run.sh extract example.zip -o restored

## ZIP and 7z

Put the password on one UTF‑8 line in a local file and pass its path with `--password-file`. Use printable ASCII for ZIP passwords. The `--password` alternative puts the value in the command line.

    ./run.sh add backup.7z --password-file key.txt --encrypt-names --split 100M example-folder
    ./run.sh test backup.7z.001 --password-file key.txt
    ./run.sh extract backup.7z.001 --password-file key.txt --threads 4 -o restored
    ./run.sh cat example.zip example-folder/notes.txt
    ./run.sh update example.zip new-file.txt
    ./run.sh replace example.zip example-folder/notes.txt edited.txt
    ./run.sh delete example.zip example-folder/old.txt

Keep all parts beside `.001`. Editing is available for single-volume ZIP and 7z. In the Windows GUI, select a text file and choose **Preview** to edit and save UTF‑8 text up to 256 KiB. Use **Edit archive** to add, replace or delete selected entries. The default thread setting is **Auto**.

TigrZip creates TZIP, ZIP, 7z, TAR, and TAR.GZ/TGZ. The RAR reader was tested on RAR4 STORE and compressed RAR5. Extraction requires a new destination folder.

Source, documentation, release checksums, and benchmark results are available in the [TigrZip repository](https://github.com/conkiubebong/TigrZip).

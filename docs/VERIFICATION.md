# TigrZip verification

## v0.3.0 Windows Setup

The published Setup executable embeds the verified Windows x64 ZIP. The lifecycle test ran on Windows 10 x64 under a standard token and installed to a temporary path with spaces and Vietnamese characters. Every installed payload file matched the portable ZIP by SHA-256. The Start menu shortcut resolved to the installed GUI, which opened and closed successfully. The installed CLI and the hidden GUI smoke tests passed.

Reinstalling the same version succeeded. Uninstall removed the installed files, Start menu shortcut, and Windows uninstall registration and retained a user-owned file. The release includes a separate SHA-256 file for the setup executable. [Windows installer build and test commands](BUILD.md#windows-x64-setup)

## v0.3.0 archive and interface checks

- The Linux x64 and Windows x64 packages were tested after unpacking. Each passed the regular TZIP, ZIP, 7z, TAR, TAR.GZ/TGZ and RAR fixture checks, including names with Vietnamese characters. The new suite covered AES, hidden 7z names, missing or wrong passwords, numbered volumes, missing volumes, replacement, deletion, and streaming a binary entry larger than 16 MiB. Restored trees were compared by SHA-256.
- The feature suite exchanged encrypted split archives with the official 7-Zip 26.06 CLI in both directions on Linux and Windows. The Windows CLI also passed the suite with 7-Zip ZS 26.05. The exchange used standard AES, Deflate and LZMA-family formats. [7-Zip 26.06](https://github.com/ip7z/7zip/releases/tag/26.06) · [7-Zip ZS 26.05](https://github.com/mcmilk/7-Zip-zstd/releases/tag/v26.05-v1.5.7-R1)
- The upstream `IArchive` update and password callbacks informed the adapter. The 7-Zip and 7-Zip ZS command-line implementations provided the reference for volume naming and compression settings. [7-Zip archive API](https://github.com/ip7z/7zip/blob/26.06/CPP/7zip/Archive/IArchive.h) · [7-Zip ZS command-line parser](https://github.com/mcmilk/7-Zip-zstd/blob/v26.05-v1.5.7-R1/CPP/7zip/UI/Common/ArchiveCommandLine.cpp)
- The Windows hidden-click suite sent pointer and text events through the actual DaoMaiUI widgets. It verified opening and extracting a ZIP, selecting a file and saving edited text, adding and replacing entries, confirming deletion, setting a password and volume size, creating multiple volumes, and unlocking the resulting archive. Fixture paths supplied the results of the native file pickers.

Run the CLI compatibility suite with the tested binary and a local 7-Zip 26.06 executable.

```sh
python3 tests/advanced.py /path/to/tigrzip-linux-x64/run.sh --reference /path/to/7zz
```

## v0.3.0 thread benchmark

The benchmark compares one and four threads on Debian 13 in WSL2, on an Intel Xeon E5-2686 v4. It uses eight mixed-content files totaling 64 MiB, compression level 1, one warmup and five timed repetitions. Both extraction settings read the same archive bytes. Every extraction is checked using SHA-256. Times measure the CLI end to end.

| Format | Median create, 1 → 4 threads | Median extract, 1 → 4 threads |
|---|---:|---:|
| ZIP | 1,732 → 548 ms | 137 → 56 ms |
| 7z | 5,626 → 1,504 ms | 814 → 307 ms |

```sh
taskset -c 10,12,14,16 python3 tools/benchmarks/threads.py \
    /path/to/tigrzip-linux-x64/run.sh --runs 5 --output thread-benchmark-linux-x64.json
```

See the median times, individual runs and binary hashes in the [v0.3.0 release](https://github.com/conkiubebong/TigrZip/releases/tag/v0.3.0). Automatic mode estimates the workload and available CPUs and memory. ZIP entries and independent 7z blocks can run in parallel. A solid block stays with one decoder instance.

## v0.2.0 archive and interface checks

The release checks extract each distribution before running it. Linux x64 ran on Debian 13 in WSL2. Windows x64 ran on the Windows host, from a path containing spaces and Vietnamese characters. Both binaries were built with [DaoMai 0.2.13](https://github.com/conkiubebong/Tigr/releases/tag/v0.2.13).

- CLI round trips covered TZIP STORE, Zstd, ZPAQ and TC1, plus ZIP, 7z, TAR, TAR.GZ and TGZ. The restored file contents matched SHA-256 hashes, and empty files and directories were retained.
- Both platforms verified and extracted RAR4 STORE and compressed RAR5 fixtures. The Linux suite also exercised link rejection, a corrupted TZIP digest and existing destination protection.
- Linux tested cross-extraction with Ouch in both directions for TAR, TAR.GZ, ZIP and 7z. Windows also verified a 7z from Ouch with empty files encoded as separate streams.
- The Windows GUI test exercised Open, List, Verify, New archive, Save archive, Cancel and Extract files with pointer events sent to the rendered DaoMaiUI controls. The extraction click calls the real archive core, and the PowerShell smoke test hashes its output. The test bypasses the native file pickers by supplying fixture paths.
- macOS builds remain blocked by compiler support for custom dynamic library calls.

## v0.2.0 Ouch 0.8.3 comparison

The benchmark ran the release CLI and the official Linux x64 GNU build of Ouch 0.8.3 on one logical CPU, CPU 10 on an Intel Xeon E5-2686 v4, with both tools using the same temporary filesystem. It used a 17,661,952-byte generated corpus with repetitive text, deterministic binary data, 512 small files, an empty file, and an empty directory. Each format had one warmup and seven timed runs with alternating tool order. The benchmark compared the path tree and contents against SHA-256 hashes after every extraction. The Ouch executable hash is pinned in the script. [Ouch 0.8.3](https://github.com/ouch-org/ouch/releases/tag/0.8.3)

TAR is uncompressed. TAR.GZ uses Deflate level 6 with both tools. ZIP uses each implementation's default Deflate settings. 7z uses LZMA2 with each writer's default options. The acceptance threshold is a sum of median create and extract times at most 97% of Ouch's, and an archive at most 105% of Ouch's size. Size and timing results apply to this corpus and host.

| Format | Create TigrZip / Ouch (ms) | Extract TigrZip / Ouch (ms) | TigrZip / Ouch (bytes) | Total time saved |
|---|---:|---:|---:|---:|
| TAR | 71.9 / 86.4 | 82.3 / 105.8 | 18,099,712 / 18,099,712 | 19.8% |
| TAR.GZ | 270.7 / 344.5 | 88.4 / 142.9 | 4,908,738 / 4,923,041 | 26.3% |
| ZIP | 258.3 / 360.3 | 84.4 / 127.3 | 4,987,013 / 4,999,191 | 29.7% |
| 7z | 15,504.2 / 22,336.9 | 108.1 / 586.0 | 4,242,765 / 4,286,225 | 31.9% |

Download and extract the two Linux x64 packages, then run the benchmark from the TigrZip repository. Replace CPU 10 with an available logical CPU on your host if needed.

```sh
taskset -c 10 python3 tools/benchmarks/compare-ouch.py \
    /path/to/tigrzip-linux-x64/run.sh \
    /path/to/ouch-x86_64-unknown-linux-gnu/ouch \
    --runs 7 --output ./benchmark-ouch-linux-x64.json
```

The [TigrZip v0.2.0 release](https://github.com/conkiubebong/TigrZip/releases/tag/v0.2.0) provides per-run measurements, tool hashes, and checksums.

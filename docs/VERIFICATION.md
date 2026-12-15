# TigrZip 0.2.0 verification

## Archive and interface checks

The release checks extract each distribution before running it. Linux x64 ran on Debian 13 in WSL2. Windows x64 ran on the Windows host, from a path containing spaces and Vietnamese characters. Both binaries were built with [DaoMai 0.2.13](https://github.com/conkiubebong/Tigr/releases/tag/v0.2.13).

- CLI round trips covered TZIP STORE, Zstd, ZPAQ and TC1, plus ZIP, 7z, TAR, TAR.GZ and TGZ. The restored file contents matched SHA-256 hashes, and empty files and directories were retained.
- Both platforms verified and extracted RAR4 STORE and compressed RAR5 fixtures. The Linux suite also exercised link rejection, a corrupted TZIP digest and existing destination protection.
- Linux tested cross-extraction with Ouch in both directions for TAR, TAR.GZ, ZIP and 7z. Windows also verified a 7z from Ouch with empty files encoded as separate streams.
- The Windows GUI test exercised Open, List, Verify, New archive, Save archive, Cancel and Extract files with pointer events sent to the rendered DaoMaiUI controls. The extraction click calls the real archive core, and the PowerShell smoke test hashes its output. The test bypasses the native file pickers by supplying fixture paths.
- macOS builds remain blocked by compiler support for custom dynamic library calls.

## Ouch 0.8.3 comparison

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

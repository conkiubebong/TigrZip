# Verification

Official DaoMai 0.2.13 Linux x64 downloaded from https://github.com/conkiubebong/Tigr/releases/download/v0.2.13/tigr-v0.2.13-linux-x64.tar.gz. SHA-256 matched upstream SHA256SUMS:
ba94eb7ca07686243d77cdff5e61c233460ce656fd7de6362274118d78750b6d

- Existing Linux evidence covers native CLI/adapter execution, TZIP STORE/Zstd/ZPAQ/TC1, ZIP/7Z/TAR/TAR.GZ, RAR4 STORE, compressed RAR5, corruption rejection and no-overwrite checks.
- After the layout/UI migration, the Windows x64 CLI and DaoMaiUI GUI compile gates pass with DaoMai 0.2.13 and `tigr_daomaiui` v0.3.2.
- The Linux smoke suite is not re-run in this environment because the packaged adapter requires `libarchive.so.13`, which is absent from the current WSL image. This is an incomplete environment check, not a passing result.
- macOS x64 compiler error: macOS: unimplemented C call in core.last_error.
- macOS arm64 compiler error: ARM64 macOS direct imports currently require libSystem.B.dylib. Tested indirect fallback also rejected.

See tools/benchmarks/smoke-linux.txt and tools/benchmarks/result-linux.txt. Benchmark is a small source-code corpus; no installed RAR5 encoder. Optional RAR environment variable in tools/benchmarks/compare.sh runs a locally installed user-provided RAR. No broad claim that TZIP wins against RAR5.

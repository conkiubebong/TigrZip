# Verification

Official DaoMai 0.2.13 Linux x64 downloaded from https://github.com/conkiubebong/Tigr/releases/download/v0.2.13/tigr-v0.2.13-linux-x64.tar.gz. SHA-256 matched upstream SHA256SUMS:
ba94eb7ca07686243d77cdff5e61c233460ce656fd7de6362274118d78750b6d

- Linux: native CLI and adapter built and executed.
- TZIP STORE, Zstd, genuine ZPAQ and TC1 modes: create/list/test/extract/diff.
- ZIP, 7Z, TAR, TAR.GZ: create/test/extract/diff.
- RAR4 STORE fixture verified/extracted. RAR5 compressed libarchive fixture verified/extracted (test.bin, 1200 bytes). RAR4 fixture with link members rejected.
- Corrupt SHA-256 and existing output rejected.
- Tigr GUI binary built; clean error without display, no interactive session verified.
- Windows CLI and GUI compiled to PE x64; DLL build and runtime not verified.
- macOS x64 compiler error: macOS: unimplemented C call in core.last_error.
- macOS arm64 compiler error: ARM64 macOS direct imports currently require libSystem.B.dylib. Tested indirect fallback also rejected.

See benchmarks/smoke-linux.txt and benchmarks/result-linux.txt. Benchmark is a small source-code corpus; no installed RAR5 encoder. Optional RAR environment variable in benchmarks/compare.sh runs a locally installed user-provided RAR. No broad claim that TZIP wins against RAR5.

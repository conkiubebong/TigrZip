# Fixtures
- rar5-compressed.rar: decoded from the libarchive v3.7.4 fixture test_read_format_rar5_compressed.rar.uu (https://github.com/libarchive/libarchive/blob/v3.7.4/libarchive/test/test_read_format_rar5_compressed.rar.uu), retained with COPYING. Contains compressed test.bin (1200 bytes).
- rar4-compressed.rar: decoded from libarchive v3.7.4 test_read_format_rar_compress_normal.rar.uu (https://github.com/libarchive/libarchive/blob/v3.7.4/libarchive/test/test_read_format_rar_compress_normal.rar.uu). Includes unsupported special/link entries and is expected to be rejected by this conservative implementation.
- rar4-store.rar: original minimal STORE-only interoperability marker with hello.txt; not a compressed RAR4 coverage claim.

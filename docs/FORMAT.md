# TZIP v2

The Tigr application writes header, selects codec and verifies metadata. One 64-byte header followed by one packed payload, no trailing data.

| Offset | Bytes | Field |
|---|---:|---|
| 0 | 8 | ASCII TIGRZIP2 |
| 8 | 1 | 0=STORE, 1=Zstd frame, 2=libzpaq level-2 stream |
| 9 | 7 | Reserved, zero |
| 16 | 8 | Raw solid TAR size (little-endian u64) |
| 24 | 8 | Payload size (little-endian u64) |
| 32 | 32 | SHA-256 of raw solid TAR |
| 64 | packed size | Encoded payload |

Validate physical lengths and flags, decode into a temporary TAR with maximum output cap 64 GiB, verify SHA-256, and use libarchive for entries. SHA-256 detects accidental corruption, not authenticity. Portable regular files/directories only. No encryption, links, split volumes, random access, or existing archive updates. Listing a solid archive requires decode of entire stream. TZIP v1 is incompatible.

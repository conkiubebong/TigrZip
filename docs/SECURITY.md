# Security and limitations

TZIP checks declared size, exact payload length, decoded SHA-256. Output limit 64 GiB. The libarchive adapter rejects absolute/traversal paths, links, special entries, duplicate and ASCII case-conflicting names, invalid DOS names. No Unicode normalization collision guarantee. Extracts into a staging directory, requires new destination, no direct archive-content execution.

ZIP and 7z use the upstream 7-Zip 26.06 cryptographic implementation. Select **Encrypt file names** for encrypted 7z headers. ZIP names remain visible. The CLI accepts a local password file so the password can stay out of its argument list.

The ZIP/7z adapter validates every archive path before writing and applies the same entry and output limits as the libarchive path. An edit writes and checks a new archive in a sibling staging directory before replacing the original. Opening numbered volumes temporarily joins their compressed bytes. Output publication uses same-filesystem hard links and extraction requires a new destination folder.

Untrusted archives may require operating system isolation. Decompression can use substantial memory and CPU, especially in ZPAQ. File-system races, Unicode name collisions and decoder bugs remain possible. Forced termination can leave staging folders or an edit reservation. The GUI runs archive operations synchronously.

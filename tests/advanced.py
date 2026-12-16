#!/usr/bin/env python3
"""Exercise ZIP/7z password, volume, direct update and threaded CLI behavior."""

import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile


PASSWORD = "test-only password"
UNICODE_FILE = "data/tiếng Việt.txt"


def run(binary, *arguments, cwd, succeeds=True):
    result = subprocess.run(
        [str(binary), *map(str, arguments)], cwd=cwd, input=b"",
        capture_output=True, timeout=180,
    )
    if (result.returncode == 0) != succeeds:
        raise AssertionError(
            f"{Path(binary).name} {arguments}: exit {result.returncode}\n"
            + (result.stdout + result.stderr).decode(errors="replace")
        )
    return result.stdout if succeeds else result.stderr


def snapshot(path):
    return {
        child.relative_to(path).as_posix(): (
            None if child.is_dir() else hashlib.sha256(child.read_bytes()).hexdigest()
        )
        for child in path.rglob("*")
    }


def encrypted_and_volumes(tigr, reference, root):
    payload = root / "data"
    payload.mkdir()
    (payload / "empty").mkdir()
    (root / UNICODE_FILE).write_text("Nội dung gốc\n", encoding="utf-8")
    (payload / "random.bin").write_bytes(hashlib.shake_256(b"tigrzip-volume").digest(65536))
    (payload / "empty.txt").touch()
    expected = snapshot(payload)
    (root / "key.txt").write_text(PASSWORD + "\n", encoding="utf-8")
    (root / "wrong.txt").write_text("other password\n", encoding="utf-8")
    key = ["--password-file", "key.txt"]

    for ext, encryption in (("7z", "-mhe=on"), ("zip", "-mem=AES256")):
        archive = f"protected.{ext}"
        extra = ["--encrypt-names"] if ext == "7z" else []
        run(tigr, "add", archive, *key, *extra, "--threads", "2", "data", cwd=root)
        if ext == "7z":
            missing = run(tigr, "list", archive, cwd=root, succeeds=False)
            assert b"Password required" in missing
        run(tigr, "test", archive, "--password-file", "wrong.txt", cwd=root, succeeds=False)
        run(tigr, "test", archive, *key, cwd=root)
        if reference:
            details = run(reference, "l", "-slt", f"-p{PASSWORD}", archive, cwd=root)
            assert b"AES" in details, details
            run(reference, "t", f"-p{PASSWORD}", archive, cwd=root)
            independent = f"reference.{ext}"
            run(reference, "a", "-v8k", f"-p{PASSWORD}", encryption, independent, "data", cwd=root)
            run(tigr, "extract", independent + ".001", *key, "-o", f"reference-{ext}", cwd=root)
            assert snapshot(root / f"reference-{ext}" / "data") == expected

        divided = f"volumes.{ext}"
        run(tigr, "add", divided, *key, *extra, "--split", "8KiB", "data", cwd=root)
        first = divided + ".001"
        second = root / (divided + ".002")
        last = sorted(root.glob(divided + ".[0-9][0-9][0-9]"))[-1]
        assert (root / first).stat().st_size == 8192 and second.stat().st_size == 8192
        assert 0 < last.stat().st_size <= 8192
        if reference:
            run(reference, "t", f"-p{PASSWORD}", first, cwd=root)
        run(tigr, "extract", first, *key, "--threads", "2", "-o", f"restored-{ext}", cwd=root)
        assert snapshot(root / f"restored-{ext}" / "data") == expected
        missing = root / "withheld"
        second.rename(missing)
        try:
            run(tigr, "extract", first, *key, "-o", f"incomplete-{ext}", cwd=root, succeeds=False)
            assert not (root / f"incomplete-{ext}").exists()
        finally:
            missing.rename(second)
        run(tigr, "delete", first, UNICODE_FILE, *key, cwd=root, succeeds=False)
        original = hashlib.sha256((root / first).read_bytes()).hexdigest()
        run(tigr, "add", divided, *key, *extra, "--split", "8K", "data", cwd=root, succeeds=False)
        assert hashlib.sha256((root / first).read_bytes()).hexdigest() == original


def direct_edit(tigr, reference, root):
    (root / "replacement.txt").write_text("Edited without unpacking\n", encoding="utf-8")
    (root / "added.txt").write_text("new entry\n", encoding="utf-8")
    new = (root / "replacement.txt").read_bytes()
    key = ["--password-file", "key.txt"]
    for ext in ("7z", "zip"):
        archive = f"protected.{ext}"
        original = (root / archive).read_bytes()
        run(tigr, "delete", archive, UNICODE_FILE, "--password-file", "wrong.txt", cwd=root, succeeds=False)
        assert (root / archive).read_bytes() == original
        run(tigr, "delete", archive, "missing.txt", *key, cwd=root, succeeds=False)
        assert (root / archive).read_bytes() == original
        run(tigr, "replace", archive, UNICODE_FILE, "replacement.txt", *key, cwd=root)
        run(tigr, "update", archive, "added.txt", *key, cwd=root)
        run(tigr, "delete", archive, "data/empty", "data/random.bin", *key, cwd=root)
        assert run(tigr, "cat", archive, UNICODE_FILE, *key, cwd=root) == new
        assert run(tigr, "cat", archive, "added.txt", *key, cwd=root) == (root / "added.txt").read_bytes()
        run(tigr, "cat", archive, "data/random.bin", *key, cwd=root, succeeds=False)
        run(tigr, "test", archive, *key, "--threads", "3", cwd=root)
        if ext == "7z":
            run(tigr, "list", archive, cwd=root, succeeds=False)
        if reference:
            run(reference, "t", f"-p{PASSWORD}", archive, cwd=root)
        assert not (root / (archive + ".tigrzip-lock")).exists()


def parallel_read(tigr, reference, root):
    corpus = root / "parallel"
    corpus.mkdir()
    for i in range(6):
        (corpus / f"sample-{i}.bin").write_bytes(hashlib.shake_256(bytes([i])).digest(512 << 10))
    expected = snapshot(corpus)
    for ext in ("zip", "7z"):
        archive = f"threads.{ext}"
        run(tigr, "add", archive, "--level", "1", "--threads", "4", "parallel", cwd=root)
        for threads in ("1", "4"):
            dest = f"{ext}-{threads}"
            run(tigr, "extract", archive, "--threads", threads, "-o", dest, cwd=root)
            assert snapshot(root / dest / "parallel") == expected
    if reference:
        run(reference, "a", "-ms=off", "-mx=1", "independent.7z", "parallel", cwd=root)
        run(tigr, "extract", "independent.7z", "--threads", "4", "-o", "independent", cwd=root)
        assert snapshot(root / "independent" / "parallel") == expected

    source = root / "large.bin"
    block = b"\x00\x1a\r\n" * 16384
    with source.open("wb") as stream:
        for _ in range(272):
            stream.write(block)
    run(tigr, "add", "large.zip", "--threads", "2", source.name, cwd=root)
    streamed = run(tigr, "cat", "large.zip", source.name, cwd=root)
    assert hashlib.sha256(streamed).digest() == hashlib.sha256(source.read_bytes()).digest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tigrzip", type=Path)
    parser.add_argument("--reference", type=Path)
    args = parser.parse_args()
    tigr = args.tigrzip.resolve(strict=True)
    reference = args.reference.resolve(strict=True) if args.reference else None
    with tempfile.TemporaryDirectory(prefix="TigrZip hết thử ") as directory:
        root = Path(directory)
        encrypted_and_volumes(tigr, reference, root)
        direct_edit(tigr, reference, root)
        parallel_read(tigr, reference, root)
    print("PASS: ZIP/7z AES, hidden headers, volumes, direct reads and updates, threaded extraction")


if __name__ == "__main__":
    main()

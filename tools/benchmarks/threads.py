#!/usr/bin/env python3
"""Compare 1 and 4 threads for ZIP and 7z on identically restored data."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import statistics
import subprocess
import tempfile
import time


def generate(root):
    root.mkdir()
    for index in range(8):
        binary = hashlib.shake_256(bytes([index])).digest(4 << 20)
        repetitive = (f"archive record {index}\n".encode() * 300_000)[:4 << 20]
        (root / f"chunk-{index}.bin").write_bytes(binary + repetitive)


def snapshot(directory):
    return {file.name: hashlib.sha256(file.read_bytes()).hexdigest() for file in directory.iterdir()}


def timed(binary, arguments, root):
    start = time.perf_counter()
    subprocess.run([binary, *arguments], cwd=root, check=True, capture_output=True, timeout=180)
    return round((time.perf_counter() - start) * 1000, 3)


def compare(binary, format, repeats, root, expected):
    samples = {str(n): {"add_ms": [], "extract_ms": [], "bytes": []} for n in (1, 4)}
    archive = root / f"corpus.{format}"
    copy = root / f"shared.{format}"
    restored = root / "restored"
    # All timed extractions read the same bytes, from the one-thread writer.
    timed(binary, ["add", copy, "--level", "1", "--threads", "1", "source"], root)
    for iteration in range(repeats + 1):
        threads = ("1", "4") if iteration % 2 == 0 else ("4", "1")
        for n in threads:
            add_ms = timed(binary, ["add", archive, "--level", "1", "--threads", n, "source"], root)
            extract_ms = timed(binary, ["extract", copy, "--threads", n, "-o", restored], root)
            if snapshot(restored / "source") != expected:
                raise AssertionError(f"Incorrect {format} extraction with {n} threads")
            if iteration:
                for key, value in (("add_ms", add_ms), ("extract_ms", extract_ms), ("bytes", archive.stat().st_size)):
                    samples[n][key].append(value)
            archive.unlink()
            shutil.rmtree(restored)
    return {
        "samples": samples,
        "median": {n: {k: statistics.median(v) for k, v in data.items()} for n, data in samples.items()},
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tigrzip", type=Path)
    parser.add_argument("--runs", type=int, default=5)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if args.runs < 3:
        parser.error("at least three runs are required")
    binary = args.tigrzip.resolve(strict=True)
    companions = ("tigrzip", "libtigrzip_backend.so", "7z.so", "tigrzip_backend.dll", "7z.dll")
    artifacts = [binary, *(binary.parent / name for name in companions)]
    report = {
        "host": platform.platform(),
        "version": subprocess.check_output([binary, "--version"], text=True).strip(),
        "runs": args.runs,
        "formats": {},
        "binary_sha256": {
            file.name: hashlib.sha256(file.read_bytes()).hexdigest()
            for file in artifacts if file.is_file()
        },
    }
    if hasattr(os, "sched_getaffinity"):
        report["cpu_affinity"] = sorted(os.sched_getaffinity(0))
    with tempfile.TemporaryDirectory(prefix="tigrzip-threads-") as directory:
        root = Path(directory)
        generate(root / "source")
        expected = snapshot(root / "source")
        report["input_bytes"] = sum(file.stat().st_size for file in (root / "source").iterdir())
        for format in ("zip", "7z"):
            result = compare(binary, format, args.runs, root, expected)
            report["formats"][format] = result
            print(format, json.dumps(result["median"]), flush=True)
    with args.output.open("x", encoding="utf-8") as output:
        json.dump(report, output, indent=2)
        output.write("\n")


if __name__ == "__main__":
    main()

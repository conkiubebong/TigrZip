#!/usr/bin/env python3
"""Benchmark TigrZip and Ouch 0.8.3 on a deterministic local corpus."""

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


FORMATS = ("tar", "tar.gz", "zip", "7z")
OUCH_LINUX_X64_SHA256 = "cd2515f236049b064792d365267afde9d8da14a9bf80985d91f254dcef0fff42"
MAX_SIZE_RATIO = 1.05
MAX_TIME_RATIO = 0.97


def generate_corpus(root):
    root.mkdir()
    (root / "empty").mkdir()
    (root / "empty.txt").touch()
    for group in range(16):
        folder = root / f"group-{group:02}"
        folder.mkdir()
        for entry in range(32):
            content = f"group={group:02} record={entry:02}\n"
            (folder / f"item-{entry:02}.txt").write_bytes(content.encode() * 64)
    with (root / "events.log").open("wb") as output:
        for block in range(128):
            for row in range(1024):
                output.write(
                    f"2026-01-01 event={row:04} batch={block:03} region=west "
                    f"result=success duration={row % 211:03} message=archive completed\n".encode()
                )
    with (root / "binary.dat").open("wb") as output:
        for block in range(128):
            output.write(hashlib.shake_256(block.to_bytes(4, "little")).digest(32768))


def snapshot(root):
    return {
        path.relative_to(root).as_posix(): (
            None if path.is_dir() else hashlib.sha256(path.read_bytes()).hexdigest()
        )
        for path in root.rglob("*")
    }


def time_command(command, directory):
    start = time.perf_counter_ns()
    result = subprocess.run(
        command, cwd=directory, capture_output=True, stdin=subprocess.DEVNULL, timeout=180,
    )
    elapsed = (time.perf_counter_ns() - start) / 1_000_000
    if result.returncode:
        detail = (result.stdout + result.stderr).decode(errors="replace").strip()
        raise RuntimeError(f"{command} exited {result.returncode}: {detail}")
    return elapsed


def unpack(tool, binary, archive, destination, root):
    if tool == "tigr":
        return time_command([binary, "extract", archive, "-o", destination], root)
    destination.mkdir()
    return time_command(
        [binary, "decompress", "-q", "-c", "1", "--here", archive], destination
    )


def benchmark(fmt, runs, binaries, root, expected):
    samples = {tool: {"add_ms": [], "extract_ms": [], "bytes": []} for tool in binaries}
    for run in range(runs + 1):
        order = ("tigr", "ouch") if run % 2 == 0 else ("ouch", "tigr")
        for tool in order:
            binary = binaries[tool]
            archive = root / f"{tool}.{fmt}"
            destination = root / f"{tool}-restored"
            if tool == "tigr":
                command = [binary, "add", archive, "--level", "6", "corpus"]
            else:
                command = [binary, "compress", "-q", "-c", "1", "-l", "6", "corpus", archive]
            add = time_command(command, root)
            extract = unpack(tool, binary, archive, destination, root)
            if snapshot(destination) != expected:
                raise RuntimeError(f"{tool} failed content check for {fmt}, run {run}")
            if run == 0:
                other = "ouch" if tool == "tigr" else "tigr"
                cross = root / f"{tool}-cross"
                unpack(other, binaries[other], archive, cross, root)
                if snapshot(cross) != expected:
                    raise RuntimeError(f"{other} failed to read {tool}'s {fmt}")
                shutil.rmtree(cross)
            else:
                samples[tool]["add_ms"].append(add)
                samples[tool]["extract_ms"].append(extract)
                samples[tool]["bytes"].append(archive.stat().st_size)
            archive.unlink()
            shutil.rmtree(destination)

    summary = {
        tool: {key: statistics.median(values) for key, values in data.items()}
        for tool, data in samples.items()
    }
    tigr, ouch = summary["tigr"], summary["ouch"]
    ratio = (tigr["add_ms"] + tigr["extract_ms"]) / (ouch["add_ms"] + ouch["extract_ms"])
    size_ratio = tigr["bytes"] / ouch["bytes"]
    return {
        "samples": samples, "median": summary, "time_ratio": ratio,
        "size_ratio": size_ratio, "pass": ratio <= MAX_TIME_RATIO and size_ratio <= MAX_SIZE_RATIO,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tigrzip", type=Path, help="TigrZip run.sh or a directly runnable CLI")
    parser.add_argument("ouch", type=Path, help="Official Ouch 0.8.3 executable")
    parser.add_argument("--runs", type=int, default=7)
    parser.add_argument("--format", action="append", choices=FORMATS)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if args.runs < 3:
        parser.error("--runs must be at least 3")
    binaries = {"tigr": args.tigrzip.resolve(), "ouch": args.ouch.resolve()}
    binary_hashes = {name: hashlib.sha256(path.read_bytes()).hexdigest() for name, path in binaries.items()}
    if platform.system() == "Linux" and platform.machine() == "x86_64":
        if binary_hashes["ouch"] != OUCH_LINUX_X64_SHA256:
            parser.error("the reference must be the official Linux x64 GNU build of Ouch 0.8.3")
    versions = {
        name: subprocess.check_output([binary, "--version"], text=True).strip()
        for name, binary in binaries.items()
    }
    if versions["ouch"] != "ouch 0.8.3":
        parser.error("the reference must be Ouch 0.8.3")
    report = {
        "versions": versions, "host": platform.platform(), "logical_cpus": os.cpu_count(),
        "entry_sha256": binary_hashes,
        "runs": args.runs, "max_size_ratio": MAX_SIZE_RATIO, "max_time_ratio": MAX_TIME_RATIO,
        "formats": {},
    }
    if hasattr(os, "sched_getaffinity"):
        report["cpu_affinity"] = sorted(os.sched_getaffinity(0))
    companion_paths = [binaries["tigr"].parent / name for name in ("tigrzip", "libtigrzip_backend.so", "libarchive.so.13", "libz.so.1")]
    report["companion_sha256"] = {path.name: hashlib.sha256(path.read_bytes()).hexdigest() for path in companion_paths if path.is_file()}
    with tempfile.TemporaryDirectory(prefix="tigrzip-bench-") as temp:
        root = Path(temp)
        generate_corpus(root / "corpus")
        expected = snapshot(root)
        report["input_bytes"] = sum(p.stat().st_size for p in (root / "corpus").rglob("*") if p.is_file())
        for fmt in args.format or FORMATS:
            result = benchmark(fmt, args.runs, binaries, root, expected)
            report["formats"][fmt] = result
            print(
                f"{fmt}: TigrZip/Ouch time {result['time_ratio']:.3f}, "
                f"size {result['size_ratio']:.3f} ({'pass' if result['pass'] else 'fail'})",
                flush=True,
            )
    with args.output.open("x", encoding="utf-8") as output:
        json.dump(report, output, indent=2)
        output.write("\n")
    return 0 if all(item["pass"] for item in report["formats"].values()) else 1


if __name__ == "__main__":
    raise SystemExit(main())

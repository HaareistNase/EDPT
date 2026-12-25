"""Compare two EDPT V192 replay logs made with identical inputs."""
import re
import statistics
import sys
from pathlib import Path

def read(path):
    data = Path(path).read_bytes()
    text = data.decode("utf-16" if data.startswith(b"\xff\xfe") else "utf-8", errors="replace")
    hashes = re.findall(r"FrameSHA (\w+)", text)
    rows = [list(map(float, s.split())) for s in re.findall(r"Grid188 (.*)", text)]
    if len(hashes) != 16 or len(rows) != 16 or "IPC replay passed" not in text:
        raise ValueError(f"{path} incomplete replay")
    if any(len(r) != 9 or not 1 <= r[8] <= 3840 * 2160 for r in rows):
        raise ValueError(f"{path} invalid grid telemetry")
    medians = re.search(r"Replay median ms [^[]+\[([^]]+)\]", text)
    worker = float(medians[1].split()[2])
    print(path, "cells", statistics.median(r[8] for r in rows),
          "BLAS ms", round(statistics.median(r[3] for r in rows), 3),
          "grid ms", round(statistics.median(sum(r[:5]) for r in rows), 3),
          "worker ms", worker)
    return hashes

if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit("compare192.py base.txt dense.txt [more logs]")
    ref = read(sys.argv[1])
    for path in sys.argv[2:]:
        other = read(path)
        differences = [i for i in range(len(ref)) if ref[i] != other[i]]
        if differences:
            sys.exit(f"{path} different frames {differences}")
        print("16/16 identical")

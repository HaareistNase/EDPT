"""Check 4K RR-1x replay outputs from two sync.py --test runs."""
from pathlib import Path
import re
import sys


def frames(path):
    data = Path(path).read_text(encoding="utf-8", errors="replace")
    found = re.findall(r"^FrameSHA ([0-9a-f]{64})\s*$", data, re.M)
    if len(found) != 16 or "IPC replay passed" not in data:
        raise ValueError(f"{path}: incomplete replay ({len(found)} frames)")
    return found


def compare(reference, candidate):
    old, new = frames(reference), frames(candidate)
    changed = [i for i, (a, b) in enumerate(zip(old, new)) if a != b]
    if changed:
        raise ValueError(f"{candidate}: differences in frames {changed}")
    print(f"{candidate}: {len(new)} identical frames")


if __name__ == "__main__":
    compare(*sys.argv[1:])

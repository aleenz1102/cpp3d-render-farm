#!/usr/bin/env python3
"""Print a GitHub Actions matrix JSON for splitting frames into chunks.

Usage: make_matrix.py --start 36 --total 20 --chunks 20
Prints: matrix={"include":[{"chunk":0,"start":36,"count":1}, ...]}
"""
import argparse, json

p = argparse.ArgumentParser()
p.add_argument("--start", type=int, required=True)
p.add_argument("--total", type=int, required=True)
p.add_argument("--chunks", type=int, required=True)
a = p.parse_args()

chunks = max(1, min(a.chunks, a.total))
base, rem = divmod(a.total, chunks)
include, offset = [], 0
for i in range(chunks):
    count = base + (1 if i < rem else 0)
    include.append({"chunk": i, "start": a.start + offset, "count": count})
    offset += count
print("matrix=" + json.dumps({"include": include}, separators=(",", ":")))

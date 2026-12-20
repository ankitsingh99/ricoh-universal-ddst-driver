#!/usr/bin/env python3
"""
protocol_diff.py — Deterministic frame & byte-region comparator for two captures.

SPDX-License-Identifier: MIT
"""

import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from protocol_dump import dump_stream  # noqa: E402


def diff_captures(path_a: str, path_b: str) -> dict:
    da = dump_stream(path_a)
    db = dump_stream(path_b)
    if "error" in da or "error" in db:
        return {"error": "INVALID_INPUT", "a": da, "b": db}

    ba = open(path_a, "rb").read()
    bb = open(path_b, "rb").read()
    common_len = min(len(ba), len(bb))
    diff_offsets = []
    in_run = False
    run_start = 0
    for i in range(common_len):
        if ba[i] != bb[i] and not in_run:
            run_start = i
            in_run = True
        elif ba[i] == bb[i] and in_run:
            diff_offsets.append([run_start, i - 1])
            in_run = False
            if len(diff_offsets) >= 50:
                break
    if in_run and len(diff_offsets) < 50:
        diff_offsets.append([run_start, common_len - 1])

    return {
        "a": {"file": da["file"], "protocol": da["protocol"], "size": da["size_bytes"], "sha256": da["sha256"]},
        "b": {"file": db["file"], "protocol": db["protocol"], "size": db["size_bytes"], "sha256": db["sha256"]},
        "identical": da["sha256"] == db["sha256"],
        "same_protocol": da["protocol"] == db["protocol"],
        "size_delta_bytes": db["size_bytes"] - da["size_bytes"],
        "diff_ranges_sample": diff_offsets,
    }


def main(argv=None) -> int:
    p = argparse.ArgumentParser(prog="protocol-diff")
    p.add_argument("file_a")
    p.add_argument("file_b")
    args = p.parse_args(argv)
    res = diff_captures(args.file_a, args.file_b)
    print(json.dumps(res, indent=2))
    return 1 if "error" in res else 0


if __name__ == "__main__":
    sys.exit(main())

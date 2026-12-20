#!/usr/bin/env python3
"""
protocol_fixture.py — Emit sanitized regression-fixture metadata for a capture file.

Refuses to generate metadata unless caller explicitly confirms capture contains
no private documents/serials (--confirm-sanitized).
SPDX-License-Identifier: MIT
"""

import argparse
import hashlib
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from protocol_dump import dump_stream  # noqa: E402


def build_fixture_metadata(path: str, source_note: str, confirm_sanitized: bool) -> dict:
    if not confirm_sanitized:
        return {
            "error": "SANITIZATION_NOT_CONFIRMED",
            "message": "Pass --confirm-sanitized only after verifying the capture contains no private documents, usernames, or serials.",
        }
    info = dump_stream(path)
    if "error" in info:
        return info
    data = open(path, "rb").read()
    return {
        "schema_version": 1,
        "fixture_file": os.path.basename(path),
        "protocol": info["protocol"],
        "size_bytes": len(data),
        "sha256": hashlib.sha256(data).hexdigest(),
        "frame_count": len(info["frames"]),
        "provenance": source_note or "unspecified",
        "sanitized_confirmed": True,
        "license": "MIT",
    }


def main(argv=None) -> int:
    p = argparse.ArgumentParser(prog="protocol-fixture")
    p.add_argument("file")
    p.add_argument("--provenance", default="synthetic test_prints fixture")
    p.add_argument("--confirm-sanitized", action="store_true")
    p.add_argument("--output")
    args = p.parse_args(argv)
    meta = build_fixture_metadata(args.file, args.provenance, args.confirm_sanitized)
    out = json.dumps(meta, indent=2)
    if "error" in meta:
        print(out, file=sys.stderr)
        return 1
    if args.output:
        fd = os.open(args.output, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
        with os.fdopen(fd, "w", encoding="utf-8") as f:
            f.write(out + "\n")
    else:
        print(out)
    return 0


if __name__ == "__main__":
    sys.exit(main())

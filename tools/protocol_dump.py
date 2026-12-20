#!/usr/bin/env python3
"""
protocol_dump.py — Read-only hex/frame inspector for DDST, Binary GDI, LHPL, and pcap captures.

SPDX-License-Identifier: MIT
"""

import argparse
import hashlib
import json
import os
import struct
import sys


def _xor(buf: bytes) -> int:
    val = 0
    for b in buf:
        val ^= b
    return val


def dump_stream(path: str) -> dict:
    if not os.path.isfile(path):
        return {"error": "FILE_NOT_FOUND"}
    data = open(path, "rb").read()
    frames = []
    proto = "unknown"

    if len(data) >= 24 and data[:4] in (b"\xd4\xc3\xb2\xa1", b"\xa1\xb2\xc3\xd4"):
        proto = "pcap"
        endian = "<" if data[:4] == b"\xd4\xc3\xb2\xa1" else ">"
        maj, mn, _tz, _sig, snap, link = struct.unpack(endian + "HHIIII", data[4:24])
        off = 24
        idx = 0
        while off + 16 <= len(data) and idx < 1000:
            _ts, _tu, incl, _orig = struct.unpack(endian + "IIII", data[off:off + 16])
            off += 16
            if incl > len(data) - off:
                frames.append({"index": idx, "offset": off - 16, "error": "truncated"})
                break
            frames.append({"index": idx, "offset": off - 16, "length": incl, "preview_hex": data[off:off + min(16, incl)].hex()})
            off += incl
            idx += 1
        meta = {"version": f"{maj}.{mn}", "snaplen": snap, "linktype": link}
    elif data.startswith(b"GDIJ"):
        proto = "gdi"
        off = 0
        meta = {}
        while off + 4 <= len(data) and len(frames) < 1000:
            magic = data[off:off + 4]
            if magic == b"GDIJ" and off + 120 <= len(data):
                sz = struct.unpack(">I", data[off + 4:off + 8])[0]
                frames.append({"type": "GDIJ", "offset": off, "length": sz})
                off += max(sz, 120)
            elif magic == b"GJET" and off + 168 <= len(data):
                sz = struct.unpack(">I", data[off + 4:off + 8])[0]
                frames.append({"type": "GJET", "offset": off, "length": sz})
                off += max(sz, 168)
            elif magic == b"GDIP" and off + 64 <= len(data):
                bands = struct.unpack(">H", data[off + 54:off + 56])[0]
                frames.append({"type": "GDIP", "offset": off, "length": 64, "bands": bands})
                off += 64
            elif magic == b"GDIB" and off + 32 <= len(data):
                plen = struct.unpack(">I", data[off + 8:off + 12])[0]
                frames.append({"type": "GDIB", "offset": off, "header": 32, "payload": plen, "truncated": off + 32 + plen > len(data)})
                if off + 32 + plen > len(data):
                    break
                off += 32 + plen
            elif magic == b"JIDG":
                frames.append({"type": "JIDG", "offset": off, "length": 4})
                break
            else:
                frames.append({"type": "UNKNOWN", "offset": off, "preview_hex": magic.hex()})
                break
    elif b"\x1bLH@sj" in data or b"@PJL ENTER LANGUAGE=LHPL" in data:
        proto = "lhpl"
        meta = {}
        for tag in (b"@sj", b"@sp", b"@ep"):
            pos = data.find(b"\x1bLH" + tag)
            if pos != -1 and pos + 64 <= len(data):
                f = data[pos:pos + 64]
                frames.append({"type": tag.decode(), "offset": pos, "length": 64, "xor_ok": _xor(f[:63]) == f[63], "preview_hex": f[:16].hex()})
    elif b"@PJL" in data[:64]:
        proto = "ddst"
        meta = {"has_jbig": b"COMPRESS=JBIG" in data, "has_dotcount": b"DOTCOUNT=" in data}
        end_hdr = data.find(b"@PJL SET IMAGELEN=")
        frames.append({"type": "PJL_HEADER", "offset": 0, "length": end_hdr if end_hdr > 0 else len(data)})
    else:
        return {"error": "UNRECOGNIZED_FORMAT", "size_bytes": len(data)}

    return {
        "file": os.path.basename(path),
        "protocol": proto,
        "size_bytes": len(data),
        "sha256": hashlib.sha256(data).hexdigest(),
        "meta": meta,
        "frames": frames,
        "privacy_warning": "Raw printer captures may contain private document contents. Keep local unless sanitized.",
    }


def main(argv=None) -> int:
    p = argparse.ArgumentParser(prog="protocol-dump")
    p.add_argument("file")
    args = p.parse_args(argv)
    res = dump_stream(args.file)
    print(json.dumps(res, indent=2))
    return 1 if "error" in res else 0


if __name__ == "__main__":
    sys.exit(main())

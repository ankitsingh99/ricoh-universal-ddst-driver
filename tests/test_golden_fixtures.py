#!/usr/bin/env python3
"""Deterministic golden-fixture validation for DDST, GDI, and LHPL .prn streams."""

import os
import struct
import sys

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PRINTS_DIR = os.path.join(REPO_ROOT, "test_prints")


def xor_bytes(buf: bytes) -> int:
    v = 0
    for b in buf:
        v ^= b
    return v


def check_ddst(path: str):
    data = open(path, "rb").read()
    assert data.startswith(b"\x1b%-12345X@PJL\r\n"), f"{path}: missing UEL/PJL start"
    assert b"@PJL SET COMPRESS=JBIG\r\n" in data, f"{path}: missing COMPRESS=JBIG"
    assert b"@PJL SET IMAGELEN=" in data, f"{path}: missing IMAGELEN"
    assert b"@PJL SET DOTCOUNT=" in data, f"{path}: missing DOTCOUNT"
    assert b"@PJL SET PAGESTATUS=END\r\n" in data, f"{path}: missing PAGESTATUS=END"
    assert b"@PJL EOJ\r\n" in data, f"{path}: missing EOJ"


def check_lhpl(path: str):
    data = open(path, "rb").read()
    assert b"@PJL ENTER LANGUAGE=LHPL\r\n" in data, f"{path}: missing LHPL switch"
    for tag in (b"@sj", b"@sp", b"@ep"):
        idx = data.find(b"\x1bLH" + tag)
        assert idx != -1 and idx + 64 <= len(data), f"{path}: missing 64B {tag!r} frame"
        frame = data[idx:idx + 64]
        assert xor_bytes(frame[:63]) == frame[63], f"{path}: bad XOR checksum in {tag!r}"
    assert b"@PJL EOJ\r\n" in data, f"{path}: missing EOJ"


def check_gdi(path: str):
    data = open(path, "rb").read()
    assert len(data) >= 120 + 168 + 64 + 32 + 4, f"{path}: truncated GDI stream"
    assert data[:4] == b"GDIJ", f"{path}: missing GDIJ"
    job_len = struct.unpack(">I", data[4:8])[0]
    assert job_len == 120, f"{path}: expected 120B GDIJ, got {job_len}"
    assert data[120:124] == b"GJET", f"{path}: missing GJET at offset 120"
    setup_len = struct.unpack(">I", data[124:128])[0]
    assert setup_len == 168, f"{path}: expected 168B GJET, got {setup_len}"
    off = 288
    assert data[off:off + 4] == b"GDIP", f"{path}: missing GDIP"
    band_count = struct.unpack(">H", data[off + 54:off + 56])[0]
    assert band_count >= 1
    off += 64
    for _ in range(band_count):
        assert data[off:off + 4] == b"GDIB", f"{path}: missing GDIB at {off}"
        plen = struct.unpack(">I", data[off + 8:off + 12])[0]
        assert plen >= 20 and (plen - 20) % 32 == 0, f"{path}: GDI band payload not 32B aligned: {plen}"
        off += 32 + plen
    assert data[off:off + 4] == b"JIDG", f"{path}: missing JIDG trailer at {off}"


def main() -> int:
    for name in (
        "ricoh_sp100_test_print.prn",
        "ricoh_sp111_test_print.prn",
        "ricoh_sp200_test_print.prn",
        "ricoh_sp200_legacy_test_print.prn",
        "ricoh_sp210_test_print.prn",
        "ricoh_sp230_test_print.prn",
        "ricoh_sp310_test_print.prn",
    ):
        check_ddst(os.path.join(PRINTS_DIR, name))
    check_lhpl(os.path.join(PRINTS_DIR, "ricoh_sp150_test_print.prn"))
    check_gdi(os.path.join(PRINTS_DIR, "ricoh_sp210su_gdi_test_print.prn"))
    print("[PASS] All 9 golden protocol fixtures validated (DDST, LHPL, Binary GDI).")
    return 0


if __name__ == "__main__":
    sys.exit(main())

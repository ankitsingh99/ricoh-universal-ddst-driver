#!/usr/bin/env python3
"""Deterministic tests for tools/driverctl.py diagnostics, redaction, and capture parsing."""

import os
import sys
import tempfile

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO_ROOT, "tools"))

import driverctl  # noqa: E402


def main() -> int:
    # 1. Redaction test
    sample = "usb://RICOH/SP%20200?serial=ABC12345&foo=1 /Users/alice/doc.pdf /home/bob/x"
    redacted, count = driverctl.redact_text(sample)
    assert "ABC12345" not in redacted and "alice" not in redacted and "bob" not in redacted
    assert count == 3

    # 2. Diagnostics report deterministic structure
    diag = driverctl.build_diagnostics_report(redact=True)
    assert diag["offline_mode"] is True
    assert diag["redaction"]["document_data_collected"] is False
    assert "environment" in diag and "cups" in diag and "dependencies" in diag

    # 3. Capture inspection on real project .prn and .pcap
    ddst = driverctl.inspect_capture(os.path.join(REPO_ROOT, "test_prints", "ricoh_sp200_test_print.prn"))
    assert ddst["format"] == "ddst" and ddst["details"]["has_dotcount"] is True
    lhpl = driverctl.inspect_capture(os.path.join(REPO_ROOT, "test_prints", "ricoh_sp150_test_print.prn"))
    assert lhpl["format"] == "lhpl" and all(f["xor_ok"] for f in lhpl["details"]["frames"])
    pcap = driverctl.inspect_capture(os.path.join(REPO_ROOT, "ricoh_capture.pcap"))
    assert pcap["format"] == "pcap" and pcap["details"]["packet_count"] > 0

    # 4. Malformed capture robustness
    with tempfile.NamedTemporaryFile(delete=False) as tf:
        tf.write(b"\xd4\xc3\xb2\xa1\x02\x00\x04\x00" + b"\x00" * 16 + b"\x00\x00\x00\x00\x00\x00\x00\x00\xff\xff\xff\xff\xff\xff\xff\xff")
        bad_pcap = tf.name
    try:
        res = driverctl.inspect_capture(bad_pcap)
        assert res["format"] == "pcap" and res["details"]["truncated"] is True
    finally:
        os.remove(bad_pcap)

    with tempfile.NamedTemporaryFile(delete=False) as tf:
        tf.write(b"NOT_A_CAPTURE")
        junk = tf.name
    try:
        res = driverctl.inspect_capture(junk)
        assert res.get("error") == "UNRECOGNIZED_FORMAT"
    finally:
        os.remove(junk)

    print("[PASS] driverctl diagnostics, redaction, and capture tests passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())

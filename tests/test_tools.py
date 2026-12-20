#!/usr/bin/env python3
"""Tests for tools/usb_device_report.py, protocol_dump.py, protocol_diff.py, and protocol_fixture.py."""

import os
import sys
import tempfile

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO_ROOT, "tools"))

import usb_device_report  # noqa: E402
import protocol_dump  # noqa: E402
import protocol_diff  # noqa: E402
import protocol_fixture  # noqa: E402


def main() -> int:
    # 1. USB report redaction
    assert "SECRET" not in usb_device_report.redact("usb://RICOH/SP200?serial=SECRET&a=1")
    rep = usb_device_report.collect_usb_report(do_redact=True)
    assert rep["redacted"] is True and isinstance(rep["entries"], list)

    # 2. protocol_dump across DDST, LHPL, GDI, and pcap
    sp200 = os.path.join(REPO_ROOT, "test_prints", "ricoh_sp200_test_print.prn")
    sp150 = os.path.join(REPO_ROOT, "test_prints", "ricoh_sp150_test_print.prn")
    sp210su = os.path.join(REPO_ROOT, "test_prints", "ricoh_sp210su_gdi_test_print.prn")
    pcap = os.path.join(REPO_ROOT, "ricoh_capture.pcap")
    assert protocol_dump.dump_stream(sp200)["protocol"] == "ddst"
    lhpl = protocol_dump.dump_stream(sp150)
    assert lhpl["protocol"] == "lhpl" and all(f["xor_ok"] for f in lhpl["frames"])
    gdi = protocol_dump.dump_stream(sp210su)
    assert gdi["protocol"] == "gdi" and gdi["frames"][0]["type"] == "GDIJ"
    assert protocol_dump.dump_stream(pcap)["protocol"] == "pcap"

    # 3. protocol_diff
    same = protocol_diff.diff_captures(sp200, sp200)
    assert same["identical"] is True and same["size_delta_bytes"] == 0
    diff = protocol_diff.diff_captures(sp200, sp150)
    assert diff["identical"] is False and diff["same_protocol"] is False

    # 4. protocol_fixture refuses without explicit --confirm-sanitized
    denied = protocol_fixture.build_fixture_metadata(sp200, "test", confirm_sanitized=False)
    assert denied.get("error") == "SANITIZATION_NOT_CONFIRMED"
    ok = protocol_fixture.build_fixture_metadata(sp200, "synthetic", confirm_sanitized=True)
    assert ok["sanitized_confirmed"] is True and ok["protocol"] == "ddst"

    # 5. Malformed input fails gracefully
    with tempfile.NamedTemporaryFile(delete=False) as tf:
        tf.write(b"INVALID_DATA")
        bad = tf.name
    try:
        assert protocol_dump.dump_stream(bad).get("error") == "UNRECOGNIZED_FORMAT"
    finally:
        os.remove(bad)

    print("[PASS] Protocol research toolkit tests passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())

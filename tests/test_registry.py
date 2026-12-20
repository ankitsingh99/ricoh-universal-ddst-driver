#!/usr/bin/env python3
"""Validate registry/devices.json against schema rules and evidence requirements."""

import json
import os
import re
import sys

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REGISTRY_PATH = os.path.join(REPO_ROOT, "registry", "devices.json")

VALID_STATUSES = {"verified", "implemented_unverified", "protocol_candidate", "experimental", "unsupported", "unknown"}
VALID_PROTOS = {"ddst", "gdi", "lhpl", "unknown"}
HEX4_RE = re.compile(r"^[0-9a-f]{4}$")
ID_RE = re.compile(r"^[a-z0-9-]+$")


def validate_registry(data: dict) -> list[str]:
    errors = []
    if data.get("schema_version") != 1:
        errors.append("schema_version must be 1")
    devices = data.get("devices")
    if not isinstance(devices, list) or not devices:
        errors.append("devices must be a non-empty list")
        return errors

    seen_ids = set()
    for d in devices:
        did = d.get("id", "")
        if not ID_RE.match(did):
            errors.append(f"Invalid device id: {did!r}")
        if did in seen_ids:
            errors.append(f"Duplicate device id: {did}")
        seen_ids.add(did)

        proto = d.get("protocol", {})
        if proto.get("id") not in VALID_PROTOS:
            errors.append(f"{did}: invalid protocol {proto.get('id')!r}")

        for ident in d.get("identities", []):
            for key in ("usb_vid", "usb_pid"):
                if key in ident and not HEX4_RE.match(ident[key]):
                    errors.append(f"{did}: invalid {key}={ident[key]!r}")

        support = d.get("support", {})
        status = support.get("status")
        scan_status = support.get("scan_status")
        if status not in VALID_STATUSES:
            errors.append(f"{did}: invalid support.status {status!r}")
        if scan_status not in VALID_STATUSES:
            errors.append(f"{did}: invalid support.scan_status {scan_status!r}")

        evidence = support.get("evidence", [])
        if status == "verified":
            real_evidence = [
                e for e in evidence
                if e.get("type") in ("physical_test", "community_report") and e.get("result") == "pass" and e.get("reference")
            ]
            if not real_evidence:
                errors.append(f"{did}: marked verified without passing physical_test/community_report evidence")
        if scan_status == "verified":
            scan_evidence = [
                e for e in evidence
                if e.get("type") == "physical_test" and e.get("result") == "pass" and "scan" in e.get("reference", "").lower()
            ]
            if not scan_evidence:
                errors.append(f"{did}: scan_status verified without physical scan evidence")

    return errors


def main() -> int:
    with open(REGISTRY_PATH, "r", encoding="utf-8") as f:
        data = json.load(f)
    errors = validate_registry(data)
    if errors:
        for e in errors:
            print(f"[FAIL] {e}", file=sys.stderr)
        return 1

    # Negative check: reject fabricated verified entry with no evidence
    bad = {"schema_version": 1, "devices": [{"id": "fake-printer", "protocol": {"id": "ddst"}, "support": {"status": "verified", "scan_status": "unsupported", "evidence": [{"type": "mock_test", "result": "pass", "reference": "mock"}]}}]}
    assert validate_registry(bad), "Validator failed to reject unverified device marked verified"

    print(f"[PASS] Registry valid ({len(data['devices'])} devices checked, negative test passed).")
    return 0


if __name__ == "__main__":
    sys.exit(main())

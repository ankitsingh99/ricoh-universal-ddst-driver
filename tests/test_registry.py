#!/usr/bin/env python3
"""Validate registry/devices.json against schema v2 rules and E0-E4 evidence requirements."""

import json
import os
import re
import sys

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REGISTRY_PATH = os.path.join(REPO_ROOT, "registry", "devices.json")

VALID_STATUSES = {"verified", "implemented_unverified", "protocol_candidate", "experimental", "unsupported", "unknown"}
VALID_EVIDENCE_LEVELS = {
    "E0_UNVERIFIED",
    "E1_PROTOCOL_INFERRED",
    "E2_COMMUNITY_REPORTED",
    "E3_PHYSICALLY_VERIFIED",
    "E4_INDEPENDENTLY_REPRODUCED",
}
VALID_PROTOS = {"ddst", "gdi", "lhpl", "unknown"}
HEX4_RE = re.compile(r"^[0-9a-f]{4}$")
ID_RE = re.compile(r"^[a-z0-9-]+$")


def validate_registry(data: dict) -> list[str]:
    errors = []
    if data.get("schema_version") != 2:
        errors.append("schema_version must be 2")
    devices = data.get("devices")
    if not isinstance(devices, list) or not devices:
        errors.append("devices must be a non-empty list")
        return errors

    seen_ids = set()
    seen_aliases = {}
    for d in devices:
        did = d.get("id", "")
        if not ID_RE.match(did):
            errors.append(f"Invalid device id: {did!r}")
        if did in seen_ids:
            errors.append(f"Duplicate device id: {did}")
        seen_ids.add(did)

        for alias in d.get("aliases", []):
            key = alias.strip().lower()
            if key in seen_aliases and seen_aliases[key] != did:
                errors.append(f"Conflicting alias {alias!r} between {seen_aliases[key]} and {did}")
            seen_aliases[key] = did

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
        ev_level = support.get("evidence_level")
        scan_ev_level = support.get("scan_evidence_level", "E0_UNVERIFIED")
        if status not in VALID_STATUSES:
            errors.append(f"{did}: invalid support.status {status!r}")
        if scan_status not in VALID_STATUSES:
            errors.append(f"{did}: invalid support.scan_status {scan_status!r}")
        if ev_level not in VALID_EVIDENCE_LEVELS:
            errors.append(f"{did}: invalid evidence_level {ev_level!r}")
        if scan_ev_level not in VALID_EVIDENCE_LEVELS:
            errors.append(f"{did}: invalid scan_evidence_level {scan_ev_level!r}")

        evidence = support.get("evidence", [])
        phys_pass = [e for e in evidence if e.get("type") == "physical_test" and e.get("result") == "pass" and e.get("reference")]
        any_pass = [e for e in evidence if e.get("type") in ("physical_test", "community_report") and e.get("result") == "pass" and e.get("reference")]

        if status == "verified" and not any_pass:
            errors.append(f"{did}: marked verified without passing physical_test/community_report evidence")
        if ev_level == "E3_PHYSICALLY_VERIFIED" and not phys_pass:
            errors.append(f"{did}: E3 requires at least 1 passing physical_test")
        if ev_level == "E4_INDEPENDENTLY_REPRODUCED":
            contributors = {e.get("contributor") for e in phys_pass if e.get("contributor")}
            if len(contributors) < 2:
                errors.append(f"{did}: E4 requires >= 2 independent physical_test contributors")
        if scan_ev_level in ("E3_PHYSICALLY_VERIFIED", "E4_INDEPENDENTLY_REPRODUCED"):
            scan_phys = [e for e in phys_pass if "scan" in e.get("reference", "").lower()]
            if not scan_phys:
                errors.append(f"{did}: scan_evidence_level {scan_ev_level} requires physical scan evidence")

    return errors


def main() -> int:
    with open(REGISTRY_PATH, "r", encoding="utf-8") as f:
        data = json.load(f)
    errors = validate_registry(data)
    if errors:
        for e in errors:
            print(f"[FAIL] {e}", file=sys.stderr)
        return 1

    # Negative tests: E4 with 1 contributor, and conflicting alias
    bad_e4 = {"schema_version": 2, "devices": [{"id": "fake-e4", "protocol": {"id": "ddst"}, "support": {"status": "verified", "scan_status": "unsupported", "evidence_level": "E4_INDEPENDENTLY_REPRODUCED", "evidence": [{"type": "physical_test", "result": "pass", "contributor": "@one", "reference": "r"}]}}]}
    assert validate_registry(bad_e4), "Validator failed to reject E4 with only 1 contributor"

    bad_alias = {"schema_version": 2, "devices": [
        {"id": "d1", "aliases": ["X1"], "protocol": {"id": "ddst"}, "support": {"status": "unknown", "scan_status": "unknown", "evidence_level": "E0_UNVERIFIED", "evidence": []}},
        {"id": "d2", "aliases": ["x1"], "protocol": {"id": "lhpl"}, "support": {"status": "unknown", "scan_status": "unknown", "evidence_level": "E0_UNVERIFIED", "evidence": []}},
    ]}
    assert validate_registry(bad_alias), "Validator failed to reject conflicting alias"

    print(f"[PASS] Registry v2 valid ({len(data['devices'])} devices checked, E0-E4 & alias negative tests passed).")
    return 0


if __name__ == "__main__":
    sys.exit(main())

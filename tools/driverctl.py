#!/usr/bin/env python3
"""
driverctl.py — Local-first diagnostics, compatibility registry, and capture analysis CLI.

Features:
  - diagnose : Gather redacted OS/CUPS/device/filter/scanner/service diagnostics (offline).
  - report   : Generate a redacted Markdown hardware report (preview only; never auto-submits).
  - registry : Query or validate registry/devices.json.
  - capture  : Read-only protocol capture (.prn / .pcap) inspection & comparison.

SPDX-License-Identifier: MIT
"""

import argparse
import hashlib
import json
import os
import platform
import re
import shutil
import struct
import subprocess
import sys
from datetime import datetime, timezone

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REGISTRY_PATH = os.path.join(REPO_ROOT, "registry", "devices.json")


def redact_text(text: str) -> tuple[str, int]:
    """Redact serial numbers, home paths, and obvious user paths. Returns (redacted, count)."""
    count = 0
    patterns = [
        (r"(?i)(serial=)[^&\s\"']+", r"\1<REDACTED>"),
        (r'("USB Serial Number"\s*=\s*")[^"]+"', r'\1<REDACTED>"'),
        (r"/Users/[^/\s\"']+", "/Users/<redacted>"),
        (r"/home/[^/\s\"']+", "/home/<redacted>"),
    ]
    out = text
    for pat, repl in patterns:
        out, n = re.subn(pat, repl, out)
        count += n
    return out, count


def _run_cmd(cmd: list[str], timeout: int = 3) -> str:
    try:
        res = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout)
        return (res.stdout or "").strip()
    except Exception:
        return ""


def load_registry() -> dict:
    with open(REGISTRY_PATH, "r", encoding="utf-8") as f:
        return json.load(f)


def build_diagnostics_report(redact: bool = True) -> dict:
    """Build a deterministic, offline-safe diagnostic report dictionary."""
    redaction_count = 0

    def maybe_redact(s: str) -> str:
        nonlocal redaction_count
        if not redact:
            return s
        rs, n = redact_text(s)
        redaction_count += n
        return rs

    cups_ver = _run_cmd(["cups-config", "--version"]) or "unavailable"
    cups_state = _run_cmd(["lpstat", "-r"]) or "unknown"
    queues_raw = _run_cmd(["lpstat", "-p"])
    queues = [maybe_redact(line) for line in queues_raw.splitlines() if line.strip()]

    git_commit = _run_cmd(["git", "-C", REPO_ROOT, "rev-parse", "--short", "HEAD"]) or "unknown"
    detect_out = _run_cmd([os.path.join(REPO_ROOT, "detect_printer.sh"), "--json"])
    detected = {}
    if detect_out:
        try:
            detected = json.loads(maybe_redact(detect_out))
        except json.JSONDecodeError:
            detected = {"status": "parse_error"}

    filters = {}
    for name in ("rastertoricohddst", "rastertoricohjbig", "rastertoricohlhpl", "rastertoricohgdi", "ricoh-scan", "ricoh-probe"):
        filters[name] = os.path.isfile(os.path.join(REPO_ROOT, name)) or shutil.which(name) is not None

    deps = {
        cmd: shutil.which(cmd) is not None
        for cmd in ("gcc", "clang", "make", "cups-config", "cupstestppd", "gs", "avahi-daemon")
    }

    error_log_tail = []
    if os.access("/var/log/cups/error_log", os.R_OK):
        try:
            with open("/var/log/cups/error_log", "r", encoding="utf-8", errors="replace") as f:
                lines = f.readlines()[-20:]
            error_log_tail = [maybe_redact(line.rstrip("\n")) for line in lines]
        except OSError:
            pass

    return {
        "schema_version": 1,
        "generated_at": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "project_version": "0.3.0",
        "git_commit": git_commit,
        "offline_mode": True,
        "environment": {
            "os": platform.system(),
            "release": platform.release(),
            "architecture": platform.machine(),
            "python": platform.python_version(),
        },
        "cups": {
            "version": cups_ver,
            "scheduler": cups_state,
            "queues": queues,
        },
        "detected_device": detected,
        "binaries_present": filters,
        "dependencies": deps,
        "recent_error_log": error_log_tail,
        "redaction": {
            "enabled": redact,
            "fields_redacted": redaction_count,
            "document_data_collected": False,
        },
        "possible_causes": _diagnose_hints(detected, cups_state, filters),
    }


def _diagnose_hints(detected: dict, cups_state: str, filters: dict) -> list[str]:
    hints = []
    if "running" not in cups_state.lower():
        hints.append("Possible cause: CUPS scheduler does not appear to be running.")
    if detected.get("status") == "not_detected":
        hints.append("Possible cause: No supported Ricoh/Lenovo USB device detected (check power, cable, and avoid unpowered USB hubs).")
    if detected.get("support_status") == "protocol_candidate":
        hints.append("Note: Detected device is a protocol_candidate (not physically verified); confirm before installing a queue.")
    if not filters.get("ricoh-scan"):
        hints.append("Info: ricoh-scan binary not present (requires libusb-1.0 to compile).")
    return hints


def inspect_capture(path: str) -> dict:
    """Read-only inspection of .prn (DDST/GDI/LHPL) or .pcap (classic libpcap) captures."""
    if not os.path.isfile(path):
        return {"error": "FILE_NOT_FOUND", "message": "Capture file does not exist."}

    with open(path, "rb") as f:
        data = f.read()

    info = {
        "file": os.path.basename(path),
        "size_bytes": len(data),
        "sha256": hashlib.sha256(data).hexdigest(),
        "privacy_warning": "Printer captures may contain private documents, usernames, or serials. Review before sharing.",
        "format": "unknown",
        "details": {},
    }

    if len(data) >= 24 and data[:4] in (b"\xd4\xc3\xb2\xa1", b"\xa1\xb2\xc3\xd4", b"\x4d\x3c\xb2\xa1", b"\xa1\xb2\x3c\x4d"):
        endian = "<" if data[:4] in (b"\xd4\xc3\xb2\xa1", b"\x4d\x3c\xb2\xa1") else ">"
        maj, min_, _tz, _sig, snaplen, linktype = struct.unpack(endian + "HHIIII", data[4:24])
        off = 24
        pkt_count = 0
        truncated = False
        while off + 16 <= len(data):
            _ts_sec, _ts_usec, incl_len, _orig_len = struct.unpack(endian + "IIII", data[off:off + 16])
            off += 16
            if incl_len > len(data) - off:
                truncated = True
                break
            off += incl_len
            pkt_count += 1
        info["format"] = "pcap"
        info["details"] = {
            "version": f"{maj}.{min_}",
            "snaplen": snaplen,
            "linktype": linktype,
            "packet_count": pkt_count,
            "truncated": truncated,
        }
    elif data.startswith(b"GDIJ"):
        info["format"] = "gdi"
        info["details"] = {
            "has_gdij": len(data) >= 120,
            "has_gjet": b"GJET" in data,
            "gdip_count": data.count(b"GDIP"),
            "gdib_count": data.count(b"GDIB"),
            "has_jidg": data.endswith(b"JIDG") or b"JIDG" in data[-16:],
        }
    elif b"@PJL ENTER LANGUAGE=LHPL" in data or b"\x1bLH@sj" in data:
        frames = []
        for tag in (b"@sj", b"@sp", b"@ep"):
            idx = data.find(b"\x1bLH" + tag)
            if idx != -1 and idx + 64 <= len(data):
                frame = data[idx:idx + 64]
                calc = 0
                for b in frame[:63]:
                    calc ^= b
                frames.append({"frame": tag.decode(), "offset": idx, "xor_ok": calc == frame[63]})
        info["format"] = "lhpl"
        info["details"] = {"frames": frames, "has_eoj": b"@PJL EOJ" in data}
    elif b"@PJL SET COMPRESS=JBIG" in data or b"@PJL SET IMAGELEN=" in data:
        info["format"] = "ddst"
        info["details"] = {
            "has_uel": data.startswith(b"\x1b%-12345X"),
            "has_dotcount": b"@PJL SET DOTCOUNT=" in data,
            "has_page_end": b"@PJL SET PAGESTATUS=END" in data,
            "has_eoj": b"@PJL EOJ" in data,
        }
    else:
        return {"error": "UNRECOGNIZED_FORMAT", "message": "Unrecognized or malformed capture file.", "size_bytes": len(data)}

    return info


def compare_captures(path_a: str, path_b: str) -> dict:
    a = inspect_capture(path_a)
    b = inspect_capture(path_b)
    return {
        "a": a,
        "b": b,
        "same_format": a.get("format") == b.get("format"),
        "same_sha256": a.get("sha256") is not None and a.get("sha256") == b.get("sha256"),
        "size_delta_bytes": (b.get("size_bytes", 0) - a.get("size_bytes", 0)),
    }


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(prog="driverctl", description="Ricoh Universal Driver local diagnostics & toolkit")
    sub = parser.add_subparsers(dest="command", required=True)

    p_diag = sub.add_parser("diagnose", help="Collect redacted local diagnostic report")
    p_diag.add_argument("--json", action="store_true", help="Output JSON")
    p_diag.add_argument("--no-redact", action="store_true", help="Disable serial/path redaction")

    p_reg = sub.add_parser("registry", help="Inspect device compatibility registry")
    p_reg.add_argument("--status", help="Filter by support status")
    p_reg.add_argument("--json", action="store_true", help="Output JSON")

    p_cap = sub.add_parser("capture", help="Read-only inspection of .prn or .pcap capture")
    p_cap.add_argument("file", help="Capture file path")
    p_cap.add_argument("--compare", help="Optional second capture file to compare")

    p_rep = sub.add_parser("report", help="Render redacted Markdown preview (never auto-submits)")
    p_rep.add_argument("--output", help="Optional file path to write report")

    args = parser.parse_args(argv)

    if args.command == "diagnose":
        report = build_diagnostics_report(redact=not args.no_redact)
        if args.json:
            print(json.dumps(report, indent=2))
        else:
            print(f"Ricoh Universal Driver Diagnostics (v{report['project_version']}, commit {report['git_commit']})")
            print(f"OS: {report['environment']['os']} {report['environment']['release']} ({report['environment']['architecture']})")
            print(f"CUPS: {report['cups']['version']} ({report['cups']['scheduler']})")
            print(f"Detected: {report['detected_device'].get('model', 'none')} [status={report['detected_device'].get('support_status', 'unknown')}]")
            print(f"Redactions applied: {report['redaction']['fields_redacted']} (document data collected: False)")
            for h in report["possible_causes"]:
                print(f"  - {h}")
        return 0

    if args.command == "registry":
        reg = load_registry()
        devices = reg.get("devices", [])
        if args.status:
            devices = [d for d in devices if d.get("support", {}).get("status") == args.status]
        if args.json:
            print(json.dumps({"schema_version": reg["schema_version"], "devices": devices}, indent=2))
        else:
            for d in devices:
                print(f"{d['id']:<24} proto={d['protocol']['id']:<5} print={d['support']['status']:<23} scan={d['support']['scan_status']}")
        return 0

    if args.command == "capture":
        if args.compare:
            print(json.dumps(compare_captures(args.file, args.compare), indent=2))
            return 0
        res = inspect_capture(args.file)
        print(json.dumps(res, indent=2))
        return 1 if "error" in res else 0

    if args.command == "report":
        report = build_diagnostics_report(redact=True)
        md = (
            "### Hardware / Diagnostics Report (Redacted Preview)\n\n"
            f"- **Version / Commit:** `v{report['project_version']}` (`{report['git_commit']}`)\n"
            f"- **OS / Arch:** {report['environment']['os']} {report['environment']['release']} ({report['environment']['architecture']})\n"
            f"- **CUPS:** {report['cups']['version']} ({report['cups']['scheduler']})\n"
            f"- **Detected Device:** {report['detected_device'].get('model', 'none')}\n"
            f"- **Support Status:** `{report['detected_device'].get('support_status', 'unknown')}`\n"
            f"- **Redactions Applied:** {report['redaction']['fields_redacted']}\n\n"
            "> Review this output before pasting into a GitHub issue. Nothing is submitted automatically.\n"
        )
        if args.output:
            with open(args.output, "w", encoding="utf-8") as f:
                f.write(md)
            print(f"[OK] Wrote redacted report preview to {args.output}")
        else:
            print(md)
        return 0

    return 1


if __name__ == "__main__":
    sys.exit(main())

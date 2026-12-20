#!/usr/bin/env python3
"""
usb_device_report.py — Read-only USB descriptor & permissions report (redacted by default).

Never sends print jobs or arbitrary protocol probes to USB hardware.
SPDX-License-Identifier: MIT
"""

import argparse
import json
import os
import platform
import re
import subprocess
import sys


def redact(text: str) -> str:
    text = re.sub(r'(?i)(serial=)[^&\s"\']+', r"\1<REDACTED>", text)
    text = re.sub(r'("USB Serial Number"\s*=\s*")[^"]+"', r'\1<REDACTED>"', text)
    text = re.sub(r"/Users/[^/\s\"']+", "/Users/<redacted>", text)
    text = re.sub(r"/home/[^/\s\"']+", "/home/<redacted>", text)
    return text


def collect_usb_report(do_redact: bool = True) -> dict:
    system = platform.system()
    source = "none"
    entries = []
    if system == "Darwin":
        source = "ioreg"
        try:
            out = subprocess.run(["ioreg", "-p", "IOUSB", "-l", "-w", "0"], capture_output=True, text=True, timeout=4).stdout
            for line in out.splitlines():
                if any(k in line for k in ("USB Product Name", "USB Vendor Name", "idVendor", "idProduct", "USB Serial Number")):
                    entries.append(redact(line.strip()) if do_redact else line.strip())
        except Exception:
            pass
    elif system == "Linux" and os.path.isdir("/sys/bus/usb/devices"):
        source = "sysfs"
        for name in sorted(os.listdir("/sys/bus/usb/devices")):
            base = os.path.join("/sys/bus/usb/devices", name)
            vid_p = os.path.join(base, "idVendor")
            pid_p = os.path.join(base, "idProduct")
            if os.path.isfile(vid_p) and os.path.isfile(pid_p):
                def rf(p):
                    try:
                        return open(p, "r", encoding="utf-8", errors="replace").read().strip()
                    except OSError:
                        return ""
                entries.append(f"{name} {rf(vid_p)}:{rf(pid_p)} {rf(os.path.join(base, 'manufacturer'))} {rf(os.path.join(base, 'product'))}".strip())
    return {
        "os": system,
        "architecture": platform.machine(),
        "source": source,
        "redacted": do_redact,
        "privacy_warning": "Review output before sharing publicly; serial numbers are redacted by default.",
        "entries": entries[:200],
    }


def main(argv=None) -> int:
    p = argparse.ArgumentParser(prog="usb-device-report")
    p.add_argument("--no-redact", action="store_true")
    p.add_argument("--json", action="store_true")
    args = p.parse_args(argv)
    rep = collect_usb_report(do_redact=not args.no_redact)
    if args.json:
        print(json.dumps(rep, indent=2))
    else:
        print(f"USB Device Report ({rep['os']} {rep['architecture']}, source={rep['source']}, redacted={rep['redacted']})")
        print(f"Warning: {rep['privacy_warning']}")
        for e in rep["entries"]:
            print(f"  {e}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

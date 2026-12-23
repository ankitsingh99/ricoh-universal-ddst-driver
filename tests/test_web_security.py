#!/usr/bin/env python3
"""Security and REST API tests for web_interface.py (hardware-independent)."""

import os
import re
import sys

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, REPO_ROOT)

import web_interface  # noqa: E402


def main() -> int:
    app = web_interface.app
    app.config["TESTING"] = True
    client = app.test_client()

    # 1. Verify CSRF protection blocks unauthenticated POST without token
    resp = client.post("/api/scan", json={"resolution": "300", "mode": "gray", "format": "png"})
    assert resp.status_code == 403, f"Expected 403 CSRF rejection, got {resp.status_code}"

    # 2. Acquire CSRF token via /scan page and confirm offline (no external CDN fonts) + security headers
    for route in ("/", "/upload", "/scan", "/jobs", "/printers", "/admin"):
        page_resp = client.get(route)
        assert page_resp.status_code == 200, f"GET {route} returned {page_resp.status_code}"
        page_body = page_resp.data.decode("utf-8")
        assert "{url_for(" not in page_body, f"Unrendered template expression on {route}"
        assert "{lan_ip}" not in page_body, f"Unrendered placeholder on {route}"
    scan_resp = client.get("/scan")
    assert scan_resp.headers.get("X-Content-Type-Options") == "nosniff"
    assert scan_resp.headers.get("X-Frame-Options") == "DENY"
    assert scan_resp.headers.get("Referrer-Policy") == "same-origin"
    csp = scan_resp.headers.get("Content-Security-Policy", "")
    assert "default-src 'self'" in csp and "frame-ancestors 'none'" in csp
    scan_html = scan_resp.data.decode("utf-8")
    assert "fonts.googleapis.com" not in scan_html, "External Google Fonts CDN should be removed"
    m = re.search(r'name="csrf-token"\s+content="([^"]+)"', scan_html)
    assert m, "CSRF meta token missing on /scan"
    token = m.group(1)

    # 3. Verify /api/scan rejects invalid inputs
    bad = client.post("/api/scan", json={"resolution": "9999;id", "mode": "gray", "format": "png"},
                      headers={"X-CSRF-Token": token})
    assert bad.status_code == 400, f"Expected 400, got {bad.status_code}"

    # 4. Verify /api/scan marks fallback preview honestly as simulated
    ok = client.post("/api/scan", json={"resolution": "300", "mode": "gray", "format": "png"},
                     headers={"X-CSRF-Token": token})
    assert ok.status_code == 200
    payload = ok.get_json()
    assert payload.get("simulated") is True, "Fallback scan must be explicitly labeled simulated=True"
    assert "0x82" in scan_html, "Scanner page should reference EP 0x82 IN"

    # 5. Verify versioned /api/v1/* endpoints
    assert client.get("/api/v1/system").get_json()["offline_mode"] is True
    devices = client.get("/api/v1/devices").get_json()
    assert devices["schema_version"] == 2 and len(devices["devices"]) >= 5
    assert client.get("/api/v1/devices/ricoh-sp-200").status_code == 200
    assert client.get("/api/v1/devices/../../etc").status_code in (400, 404)
    assert client.get("/api/v1/scanners").status_code == 200
    diag = client.get("/api/v1/diagnostics").get_json()
    assert diag["redaction"]["document_data_collected"] is False

    # 6. Verify PostScript escaping & HTML escaping helpers
    escaped_ps = web_interface.ps_escape("q(a)\\b\nshowpage")
    assert "\n" not in escaped_ps and "\\(" in escaped_ps and "\\)" in escaped_ps
    assert app.config["MAX_CONTENT_LENGTH"] >= 1024 * 1024

    print("[PASS] Web UI security & /api/v1/* tests passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())

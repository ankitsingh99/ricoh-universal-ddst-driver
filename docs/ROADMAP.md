# Roadmap & Implementation Status

Status vocabulary follows the project evidence rules: `verified`, `implemented_unverified`, `experimental`, `planned`, `blocked`, `unsupported`.

| Phase / Workstream | Status | Notes |
| :--- | :--- | :--- |
| **Phase 0 — Repository Audit** (`docs/REPOSITORY_AUDIT.md`) | `verified` | Completed on baseline `7da8afc`; licence, security, and doc-vs-code gaps recorded. |
| **Phase 1A — C Core & Web/Docker Hardening** | `implemented_unverified` | Overflow guards, PJL/PS sanitization, CSRF/XSS/loopback defaults, lock path hardening, sanitizer runner. |
| **Phase 1B — Device Registry & Quirks** (`registry/devices.json`, `src/libricohwire/device_quirks.c`) | `implemented_unverified` | Versioned JSON schema + validator + honest support labels + no invented VID/PIDs. |
| **Phase 1C — Diagnostics & Capture Toolkit** (`ricoh-probe`, `tools/driverctl.py`) | `implemented_unverified` | Redacted diagnostics, dry-run wire inspection, read-only capture analyzer. |
| **Phase 1D — Installer & Network Script Hardening** | `implemented_unverified` | `--dry-run`, install manifest, safe unshared/loopback defaults, `--lan` opt-in. |
| **Phase 2 — PAPPL / IPP Printer Application** (`src/pappl/ricoh_pappl.c`) | `experimental` / `blocked` | Adapter scaffold written; requires `libpappl` and physical printer test to build & verify. |
| **Phase 3 — SANE Backend** (`src/sane/ricohrtscan.c`) | `experimental` / `blocked` | Backend adapter over `libricohscanner.a`; requires `sane-backends` headers and physical SP 210SU/100SU/111SU hardware scan. |
| **Phase 4 — eSCL / AirScan Network Scanner Bridge** | `planned` | No eSCL HTTP/XML server exists yet; will be built after physical `ricoh-scan`/SANE validation. |
| **Phase 5 — Raspberry Pi / SBC Appliance** (`docker-compose.yml`, systemd, udev, docs) | `implemented_unverified` | Packaging templates & guide provided; needs physical ARM64 board + printer test. |
| **Phase 6 — OCR / Paperless-ngx & Home Assistant** | `planned` | Deferred until scanner acquisition is physically verified on real hardware. |
| **Native Windows Kernel Driver** | `unsupported` (out of scope) | Prefer standard IPP Everywhere over LAN once PAPPL is validated. |

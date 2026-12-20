# Architecture Decision Records (ADR-0001 through ADR-0008)

- **ADR-0001 — Modular Architecture:** Keep protocol engines (`src/libricohwire/`, root filters, `scanner/`) independent of PAPPL, SANE, eSCL, web UI, and packaging. See [`../architecture/ADR-0001-modular-platform.md`](../architecture/ADR-0001-modular-platform.md).
- **ADR-0002 — PAPPL Printer Application:** Target `libpappl` as an optional, separate adapter (`src/pappl/ricoh_pappl.c`) reusing `libricohwire`; retain legacy CUPS filters/PPDs until physically validated with rollback.
- **ADR-0003 — Shared Scanner Core:** Expose one transport-independent API (`src/scan/scanner_core.*`) wrapping `scanner/ricoh_scanner.c` so CLI, SANE (`src/sane/ricohrtscan.c`), and future eSCL share one protocol implementation.
- **ADR-0004 — Compatibility Evidence:** Require `E0_UNVERIFIED`–`E4_INDEPENDENTLY_REPRODUCED` on every registry entry; forbid promoting `E0`/`E1` without physical test metadata and independent reproduction for `E4`.
- **ADR-0005 — USB Transport:** Use injected ops tables (`RicohUsbOps` for `libusb`, `ricoh_transport_t` + mock transport for `libricohwire`) so hardware-free CI can test partial writes, timeouts, disconnects, and invalid endpoints.
- **ADR-0006 — Gateway / Web UI:** Web UI (`web_interface.py`) is optional, local-first, and unprivileged; core printing/scanning must never depend on it.
- **ADR-0007 — Security Defaults:** Loopback-only bindings (`127.0.0.1`), `printer-is-shared=false`, explicit `--lan` opt-in, CSRF + HTML/PS/PJL escaping, `outcome_unknown` on ambiguous mid-write disconnects, and serial/path redaction in reports.
- **ADR-0008 — Packaging:** Tier 1 = Linux `x86_64` + macOS `arm64`; keep BSD/Solaris/OpenWrt/RPM/Arch/Homebrew definitions honest and disclose vendored GPL JBIG-KIT 2.1 (`MIT AND GPL-2.0-or-later`).

# ADR-0001: Incremental Modular Platform Architecture

**Status:** Accepted  
**Date:** 2026-12-20

## Context
`ricoh-universal-ddst-driver` currently provides working CUPS filters (`rastertoricohddst`, `rastertoricohjbig`, `rastertoricohlhpl`, `rastertoricohgdi`), a mock-tested scanner library (`libricohscanner.a`), shell installers, and a Flask web portal. Moving toward CUPS 3.0 / PAPPL, SANE, and safer multi-device diagnostics requires decoupling without rewriting verified protocol engines.

## Decisions
1. **Keep existing CUPS filter entry points intact** at repository root so existing build, packaging, and `>= 95%` gcov suites continue working without churn.
2. **Introduce `src/libricohwire/`** as the shared error-code, quirks-table, and framing/helper library reused by `ricoh-probe`, fuzz harnesses, and optional PAPPL adapter (`src/pappl/ricoh_pappl.c`).
3. **Single source of truth for device compatibility** in `registry/devices.json` with strict JSON validation forbidding `verified` status without evidence metadata.
4. **Loopback-only, local-first defaults** across `web_interface.py`, `setup.sh`, `enable_network_printing.sh`, and `docker-compose.yml`. LAN exposure requires explicit operator opt-in.
5. **Gateway semantics (future PAPPL/IPP service):** Do not misuse `ipp-usb` for proprietary DDST/GDI/LHPL printers. Track ambiguous mid-job disconnects as `outcome_unknown` rather than blindly retrying and duplicating printed pages.
6. **Optional adapters gated cleanly:** `src/pappl/ricoh_pappl.c` and `src/sane/ricohrtscan.c` compile only when `libpappl` / `sane-backends` headers are present.
7. **eSCL/AirScan deferred** until physical scanning is confirmed via `ricoh-scan` or SANE.

## Consequences
- Zero behavioral regression for verified printers (SP 150/150SU, SP 200, SP 203SFNw, Lenovo LJ2268).
- Clear honesty boundary between mock-tested / experimental code and physically verified support.
- Vendored GPL JBIG-KIT 2.1 licensing issue is surfaced transparently in `docs/REPOSITORY_AUDIT.md`.

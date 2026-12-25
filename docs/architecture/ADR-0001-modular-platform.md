# ADR-0001: Incremental Modular Platform Architecture

**Status:** Accepted  
**Date:** 2026-12-20

## Context
`ricoh-universal-ddst-driver` currently provides working CUPS filters (`rastertoricohddst`, `rastertoricohjbig`, `rastertoricohlhpl`, `rastertoricohgdi`), a mock-tested scanner library (`libricohscanner.a`), shell installers, and a Flask web portal. Moving toward CUPS 3.0 / PAPPL, SANE, and safer multi-device diagnostics requires decoupling without rewriting verified protocol engines.

## Decisions
1. **Keep existing CUPS filter entry points intact** at repository root so existing build, packaging, and `>= 95%` gcov suites continue working without churn.
2. **Introduce `src/libricohwire/`** as the shared error-code, quirks-table, and framing/helper library reused by `ricoh-probe` and fuzz harnesses.
3. **Single source of truth for device compatibility** in `registry/devices.json` with strict JSON validation forbidding `verified` status without evidence metadata (`E0_UNVERIFIED`–`E4_INDEPENDENTLY_REPRODUCED`).
4. **Loopback-only, local-first defaults** across `web_interface.py`, `setup.sh`, `enable_network_printing.sh`, and `docker-compose.yml`. LAN exposure requires explicit operator opt-in.
5. **Gateway semantics (future PAPPL/IPP service):** Do not misuse `ipp-usb` for proprietary DDST/GDI/LHPL printers. Track ambiguous mid-job disconnects as `outcome_unknown` rather than blindly retrying and duplicating printed pages.
6. **Transport boundaries:** CUPS print filters stream bytes to `stdout`; discovery is read-only (`ioreg` / `/sys/bus/usb/devices` / CUPS USB backend); `scanner/ricoh_usb_scanner.c` injects `RicohUsbOps` over interface `1`, EP `0x02` OUT / `0x82` IN; `src/libricohwire/common/ricoh_mock_transport.c` provides scripted mock responses and error injection for hardware-free tests.
7. **Deferred adapters (PAPPL, SANE, eSCL/AirScan):** Revisit once physical scanning (`ricoh-scan`) and `libpappl` integration hosts are available.
8. **Packaging & licensing:** Tier 1 = Linux `x86_64` and macOS `arm64`; vendored JBIG-KIT 2.1 stays disclosed as `MIT AND GPL-2.0-or-later`.

## Consequences
- Zero behavioral regression for verified printers (SP 150/150SU, SP 200, SP 203SFNw, Lenovo LJ2268).
- Clear honesty boundary between mock-tested / experimental code and physically verified support.
- Vendored GPL JBIG-KIT 2.1 licensing issue is surfaced transparently in `docs/REPOSITORY_AUDIT.md`.

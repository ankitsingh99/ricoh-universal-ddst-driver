# Baseline Audit — Open Legacy Print & Scan (`ricoh-universal-ddst-driver`)

**Date:** 2026-12-20  
**Branch / Baseline Commit:** `main` at `112fef4` (CI & CodeQL passing on `ubuntu-latest` and `macos-latest`)  
**Supersedes / Extends:** [`docs/REPOSITORY_AUDIT.md`](../REPOSITORY_AUDIT.md)

---

## 1. Component Inventory & Source-File Map

| Layer | File(s) | Purpose | Status |
| :--- | :--- | :--- | :--- |
| DDST filter | `rastertoricohddst.c` | Universal PJL + ITU-T T.82 JBIG1 filter | `implemented` (`E3` on SP 200 & SP 203SFNw) |
| Legacy JBIG filter | `rastertoricohjbig.c` | Retained SP 200 filter | `implemented` |
| LHPL filter | `rastertoricohlhpl.c`, `jbig/jbig85.*`, `jbig/jbig_ar.*` | PJL + 64B `@sj`/`@sp`/`@ep` XOR + T.85 JBIG | `implemented` (`E4` on Lenovo LJ2268, `E2` on SP 150/150SU) |
| Binary GDI filter | `rastertoricohgdi.c`, `gdi/ricoh_gdi.*`, `gdi/ricoh_jbig.*` | 120B `GDIJ`, 168B `GJET`, 64B `GDIP`, 32B `GDIB`, 4B `JIDG` | `implemented` (`E1_PROTOCOL_INFERRED`) |
| Shared core | `src/libricohwire/` | Error taxonomy, checked math, PJL/serial sanitization, quirks table, normalized raster, job FSM, mock USB transport | `implemented` (unit + sanitizer tested) |
| Scanner core | `scanner/ricoh_{scanner,protocol,runtime,image,usb_scanner,scan}.*`, `src/scan/scanner_core.*` | RtScan bulk protocol, atomic temp-file sink, libusb transport adapter, shared API | `implemented` (`E1_PROTOCOL_INFERRED`, mock-tested only) |
| Optional adapters | `src/pappl/ricoh_pappl.c`, `src/sane/ricohrtscan.c` | Gated PAPPL & SANE scaffolds | `experimental` (deps absent locally) |
| Discovery & probe | `detect_printer.sh`, `tools/ricoh_probe.c` | Read-only USB/IEEE-1284 lookup, dry-run headers, serial redaction | `implemented` |
| Toolkit & diagnostics | `tools/driverctl.py`, `tools/usb_device_report.py`, `tools/protocol_dump.py`, `tools/protocol_diff.py`, `tools/protocol_fixture.py` | Local-only diagnostics, USB descriptor report, capture dump/diff/fixture metadata | `implemented` |
| Gateway / Web UI | `web_interface.py`, `enable_network_printing.sh`, `Dockerfile`, `docker-compose.yml` | Loopback-default Flask UI + `/api/v1/*`, opt-in LAN/AirPrint sharing | `implemented` (security-hardened) |
| Registry | `registry/devices.json`, `registry/schema.json`, `SUPPORTED_MODELS.md` | Machine-readable compatibility DB (`E0`–`E4`) | `implemented` |
| Tests | `tests/`, `test_prints/` | Coverage (`>= 95%`), GDI, scanner mocks, golden fixtures, registry, web security, driverctl, tools, ASan/UBSan + fuzz harness, multi-OS | `passing` |

---

## 2. Build & Test Commands That Pass

- `bash -n setup.sh uninstall.sh detect_printer.sh enable_network_printing.sh test_print.sh packaging/*.sh tests/*.sh` — PASS
- `cupstestppd -W filters ppd/*.ppd` — PASS (9 PPDs; 4 non-fatal paper-name warnings in `ricoh-sp210su.ppd`)
- `make clean && make CFLAGS="-O2 -Wall -Wextra -Werror" all` — PASS (builds 4 filters, `libricohscanner.a`, `libricohwire.a`, `ricoh-probe`)
- `make test-gdi`, `make test-scanner`, `make test-registry`, `make test-golden`, `make test-driverctl`, `make test-web`, `make test-sanitizers`, `make test-coverage`, `make test-os`, `make test-core`, `make test-tools` — PASS (verified in CI `5064257` & local)

---

## 3. Mandatory Discrepancy Resolution (Endpoints, Opcodes, VID/PID, Checksums)

| Item | Previous Doc Claim | Actual Source Code | Resolution & Evidence Level |
| :--- | :--- | :--- | :--- |
| Scanner Bulk IN Endpoint | `0x81` in older docs/UI | `0x82` (`scanner/ricoh_usb_scanner.c:12`) | **Unified to `0x02` OUT / `0x82` IN** across repo. Evidence: `source-code confirmed` (not yet descriptor-confirmed on physical hardware). |
| Scanner Interface | unspecified | `1` (`RICOH_SCAN_INTERFACE`) | `source-code confirmed` |
| Scanner Opcodes | `SYSTEM_DESIGN.md:373` labeled `0x04` as "Fetch Chunk" | `scanner/ricoh_protocol.h`: `0x01` `GET_STATUS`, `0x02` `GET_PARAMETER`, `0x03` `SET_PARAMETER`, `0x04` `START_SCAN`, `0x05` `STOP_SCAN`, `0x09` `SET_LUT` | **Fixed in `SYSTEM_DESIGN.md` & `docs/protocols/RTSCAN.md`.** `0x04` is `START_SCAN` (write-only). |
| Scanner VID/PIDs | Broadly claimed SP 150SU/200SF/230SF/310SF | `05ca:044f` (SP 210SU–213SU), `05ca:042c` (SP 100SU), `05ca:0448` (SP 111SU/112SU) | `source-code confirmed` only; `E1_PROTOCOL_INFERRED`. |
| `ricoh_capture.pcap` | Referenced generically | Classic pcap v2.4, `linktype=249` (`LINKTYPE_USBPCAP`), 24 packets, 154 KB | **SP 200 print capture** (no RtScan descriptor confirmation). |
| Binary GDI Headers | Older `test_prints/README.md` said 16B headers & `GJET` = end | `gdi/ricoh_gdi.h`: `GDIJ` 120B, `GJET` 168B (setup), `GDIP` 64B, `GDIB` 32B, `JIDG` 4B (end), cancel 16B | **Fixed in `test_prints/README.md` & `SYSTEM_DESIGN.md`.** |
| Strict aliasing in `count_dots()` | Cast `unsigned char*` → `const uint64_t*` | `rastertoricohddst.c` & `rastertoricohjbig.c` | **Fixed** using `memcpy(&word, p, sizeof(word))`. |

---

## 4. Compatibility Evidence Classification (`E0`–`E4`)

- **`E4_INDEPENDENTLY_REPRODUCED`**: Lenovo LJ2268 (`17ef:5439`, LHPL printing — `@glamic` macOS ARM64 & `@keithubyte` Ubuntu 26.04 x86_64, A4 & A5).
- **`E3_PHYSICALLY_VERIFIED`**: Ricoh SP 200 (DDST, maintainer macOS ARM64 & Linux USB); Ricoh SP 203SFNw (DDST, `@o-sokhan` macOS USB).
- **`E2_COMMUNITY_REPORTED`**: Ricoh SP 150 / SP 150SU (LHPL, `@maxrys` issue `#1`; exact OS/arch/revision not fully captured in repo).
- **`E1_PROTOCOL_INFERRED`**: SP 100/100SU (`05ca:042c`), SP 110/111/112 (`05ca:0448`), SP 210, SP 210SU (`05ca:044f`), SP 230, SP 310, and all RtScan scanner targets (mock tests only).
- **`E0_UNVERIFIED`**: Lenovo LJ2208/M7208/M7268/M100D/L100D and generic Gestetner/Lanier/Savin/Nashuatec/Rex-Rotary/NRG/Infotec OEM candidates.

---

## 5. CI Coverage vs Physical Hardware Coverage

- **Tier 1 / CI-tested:** Linux `x86_64` (Ubuntu 26.04 runner), macOS `arm64`.
- **Tier 2 / Partial:** Linux `arm64` (Docker multi-arch publish job only; no native CI unit test job).
- **Tier 3 / Simulated or Build Instructions Only:** macOS `x86_64`, FreeBSD/OpenBSD/NetBSD, Solaris/illumos, Alpine/Fedora/Arch/OpenWrt.

---

## 6. Network Exposure, Privilege Model & Packaging

- **Default listeners:** `web_interface.py` binds `127.0.0.1:5000`; `Dockerfile`/`docker-compose.yml` bind `127.0.0.1:631`; `setup.sh` configures `printer-is-shared=false`; `enable_network_printing.sh` requires explicit `--lan` for `cupsctl --remote-any`.
- **Upgrades & rollback:** `setup.sh` updates existing queues idempotently and writes `/var/lib/ricoh-driver/manifest`; `uninstall.sh --dry-run` previews removal of project-owned files only.
- **Licensing note:** Vendored `jbig/jbig85.*` and `jbig/jbig_ar.*` carry `JBG85_LICENCE "GPL"`. Keep redistribution notices accurate in `packaging/` and future release notes.

---

## 7. Prioritized Implementation Sequence

1. **Completed in this sprint (P0/P1 foundation):** `E0`–`E4` registry & validator, strict-aliasing fix, normalized raster contract, mock USB transport, job lifecycle FSM (`outcome_unknown`), shared scanner core API, `docs/protocols/*.md`, `ADR-0001..0008`, `tools/{usb_device_report,protocol_dump,protocol_diff,protocol_fixture}.py`, OpenWrt `ipk` & Avahi configs, expanded CI tests.
2. **Next (requires Linux deps & physical hardware):** Compile & integration-test `ricoh-scan` (`libusb-1.0`), `ricoh-pappl` (`libpappl`), and `libsane-ricohrtscan.so` (`sane-backends`) on real hardware.
3. **Later (P2/P3):** eSCL HTTP/XML server (only after `E3` scan), OCRmyPDF/Paperless-ngx optional pipeline.

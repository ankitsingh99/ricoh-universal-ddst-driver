# Repository Audit — `ricoh-universal-ddst-driver`

**Audit Date:** 2026-12-20  
**Branch / Baseline Commit:** `main` at `7da8afc` (working tree clean; latest tag `v0.3.0` at `5f9df8e`)  
**Audit Environment:** macOS (Darwin ARM64), `gcc`/`clang`/`cc`, GNU `make`, `bmake`, `cups-config`, `cupstestppd`, `python3`, Homebrew (`cups`, `jbigkit`, `jbig2dec`, `llvm`, `tesseract`).  
**Absent in Local Environment:** `libusb-1.0`, `libpappl`, `sane-backends`, `shellcheck`, `cppcheck`, `clang-tidy`, `docker`.

---

## 1. Directory Tree & Module Responsibilities

| Path | Responsibility | Status |
| :--- | :--- | :--- |
| `rastertoricohddst.c` | Universal CUPS raster filter for Ricoh DDST (PJL + ITU-T T.82 JBIG1 via `libjbig`, `DOTCOUNT`, duplex, tray, `pad_to_page`) | `implemented` (`SP 200`, `SP 203SFNw` verified) |
| `rastertoricohjbig.c` | Legacy SP 200 CUPS raster filter (PJL + JBIG1, retained for backward compatibility) | `implemented` (`SP 200` lineage) |
| `rastertoricohlhpl.c` | CUPS raster filter for LHPL (PJL + 64B `@sj`/`@sp`/`@ep` XOR frames + vendored T.85 JBIG-KIT + 128-row top pad + A5 centering) | `implemented` (`SP 150`/`SP 150SU`, `Lenovo LJ2268` verified) |
| `rastertoricohgdi.c` | Clean-room CUPS raster filter for SP 210SU Binary GDI (`GDIJ`/`GJET`/`GDIP`/`GDIB`/`JIDG`) | `implemented_unverified` |
| `gdi/` (`ricoh_gdi.*`, `ricoh_jbig.*`) | Binary GDI framing (120B `GDIJ`, 168B `GJET`, 64B `GDIP`, 32B `GDIB`, 4B `JIDG`, 16B cancel) and 32B-aligned JBIG1 helper | `implemented_unverified` |
| `jbig/` (`jbig85.*`, `jbig_ar.*`) | Vendored JBIG-KIT 2.1 T.85 encoder (**GPL licence — see Section 8**) | Vendored dependency |
| `scanner/` (`ricoh_scanner.*`, `ricoh_protocol.*`, `ricoh_runtime.*`, `ricoh_image.*`, `ricoh_usb_scanner.*`, `ricoh_scan.c`) | Reverse-engineered RtScan USB bulk scanner library (`libricohscanner.a`) and CLI (`ricoh-scan`) targeting `05ca:044f`, `05ca:042c`, `05ca:0448` (EP `0x02` OUT / `0x82` IN) | `implemented_unverified` (mock-tested only; no physical scan reported) |
| `ppd/` | 9 Adobe PPD 4.3 profiles (`sp100`, `sp111`, `sp150`, `sp200`, `sp200-legacy`, `sp210`, `sp210su`, `sp230`, `sp310`) | `implemented` (`cupstestppd` PASS) |
| `detect_printer.sh` | USB/IEEE-1284/CUPS/IOKit/sysfs printer discovery & `--report`/`--submit` GitHub issue generator | `implemented` (issues identified below) |
| `enable_network_printing.sh` | Enables CUPS sharing + macOS LaunchAgent / Linux Avahi AirPrint mDNS advertisement | `implemented` (security issues below) |
| `setup.sh` / `uninstall.sh` | Multi-OS dependency install, build, install, queue registration, and removal | `implemented` (idempotence/safety gaps below) |
| `test_print.sh` | Submits single-page plain-text test print to CUPS queue | `implemented` |
| `web_interface.py` | Flask print management portal & scanner UI (1929 lines) | `implemented` (high-severity security & accuracy gaps below) |
| `test_prints/` | 9 pre-generated `.prn` streams, `.log` emulation reports, `dissect_stream.py`, `generate_prints.py`, `generate_all.sh` | `implemented` |
| `ricoh_capture.pcap` | 154 KB USB capture file (no accompanying provenance/redaction metadata file yet) | Needs provenance note |
| `tests/` | Unit tests for DDST/JBIG/LHPL (`run_coverage.sh`), GDI (`test_unit_gdi*.c`), scanner mocks (`tests/scanner/`), `test_network_printing.sh`, `test_os_compatibility.sh` | `implemented` |
| `packaging/` | `build_deb.sh`, `build_pkg.sh`, `build_tarball.sh` | `implemented` |
| `Dockerfile` | Multi-stage Debian bookworm-slim CUPS print server container | `implemented` (critical security defaults below) |
| `.github/workflows/` | `ci.yml` (`ubuntu-latest`, `macos-latest`), `release.yml` (tag builds `.deb`, `.pkg`, `.tar.gz`, `.zip`, `SHA256SUMS.txt`, GHCR image) | `implemented` |

---

## 2. Build Graph & Linker Requirements

- `rastertoricohddst` ← `rastertoricohddst.c` + `-lcups -lcupsimage -ljbig`
- `rastertoricohjbig` ← `rastertoricohjbig.c` + `-lcups -lcupsimage -ljbig`
- `rastertoricohlhpl` ← `rastertoricohlhpl.c` + `jbig/jbig85.c` + `jbig/jbig_ar.c` + `-lcups -lcupsimage -ljbig`
- `rastertoricohgdi` ← `rastertoricohgdi.c` + `gdi/ricoh_gdi.c` + `gdi/ricoh_jbig.c` + `-lcups -lcupsimage -ljbig`
- `libricohscanner.a` ← `scanner/ricoh_{scanner,protocol,runtime,image}.c` (no external deps)
- `ricoh-scan` ← `scanner/ricoh_scan.c` + `scanner/ricoh_usb_scanner.c` + `libricohscanner.a` + `-lusb-1.0` (skipped gracefully when `libusb-1.0` is missing)

On macOS ARM64, the four print filters dynamically link only system libraries (`/usr/lib/libcups.2.dylib`, `/usr/lib/libcupsimage.2.dylib`, `/usr/lib/libSystem.B.dylib`); `libjbig` links statically.

---

## 3. Supported OS / Architecture Matrix (CI vs README)

| Target | Demonstrated by CI (`ci.yml` / `release.yml`) | README Claims | Gap |
| :--- | :--- | :--- | :--- |
| Linux `x86_64` (Ubuntu) | **Yes** (build, test, `.deb`, tarball) | Yes | None |
| Linux `arm64` | Docker multi-arch build only (`release.yml`), no native CI test job | Yes | No ARM64 unit test CI or `.deb` artifact |
| macOS `arm64` | **Yes** (build, test, `.pkg`, tarball) | Yes | Unsigned `.pkg` (Gatekeeper warning) |
| macOS `x86_64` | No | Yes | Not built/tested in CI; not lipo universal |
| FreeBSD / OpenBSD / NetBSD / Solaris / Alpine / Fedora / Arch | Path-logic simulation only (`test_os_compatibility.sh`) | Yes | No native CI jobs |

---

## 4. Hardware Verification Evidence vs Claims

| Exact Model | Protocol | Print Status | Scan Status | Evidence |
| :--- | :--- | :--- | :--- | :--- |
| Ricoh SP 200 | DDST | `verified` | `unsupported` (print-only) | Maintainer USB tests (macOS Apple Silicon & Linux) |
| Ricoh SP 203SFNw | DDST | `verified` | `implemented_unverified` (no matching PID in `ricoh_usb_scanner.c`) | `@o-sokhan` macOS USB test (`pad_to_page` PR) |
| Ricoh SP 150 / SP 150SU | LHPL | `verified` | `implemented_unverified` (no matching PID in `ricoh_usb_scanner.c`) | `@maxrys` report in issue `#1` |
| Lenovo LJ2268 | LHPL | `verified` | `unsupported` (print-only) | `@glamic` (macOS ARM64) & `@keithubyte` (Ubuntu 26.04 x86_64, issue `#9`) |
| Ricoh SP 100 / SP 111 / SP 210 / SP 230 / SP 310 | DDST | `implemented_unverified` | `protocol_candidate` (SP 100SU `05ca:042c`, SP 111SU/112SU `05ca:0448`) | Extrapolated from DDST spec |
| Ricoh SP 210SU MFP | Binary GDI / RtScan | `implemented_unverified` | `implemented_unverified` (`05ca:044f`, mock-tested only) | Clean-room implementation; **no physical scan report** |
| Lenovo LJ2208 / M7208 / M7268 / M100D / L100D | LHPL | `protocol_candidate` | `unknown` | Unverified OEM candidates |
| Gestetner / Lanier / Savin / Nashuatec / Rex-Rotary / NRG / Infotec | DDST / LHPL | `protocol_candidate` | `unknown` | Generic OEM investigation targets |

---

## 5. Gaps Between README, Source, and Tests

1. **Missing eSCL / AirScan bridge:** `README.md` mentions "eSCL/AirScan network bridges", but **no eSCL server code exists** in the repository.
2. **`/api/scan` lies on success:** `web_interface.py` executes `ricoh-scan` into `/tmp/scan_<pid>.pgm`, never reads or deletes that file, and **always returns a hardcoded calibration SVG** claiming success.
3. **`test_prints/README.md` GDI header sizes are wrong:** Documents 16-byte headers and says `GJET` is job end; actual `gdi/ricoh_gdi.h` uses 120B `GDIJ`, 168B `GJET` (setup), 64B `GDIP`, 32B `GDIB` (band), 4B `JIDG` (job end), and 16B cancel.
4. **Hardcoded `0x81` endpoint in `web_interface.py`:** Actual `scanner/ricoh_usb_scanner.c` uses `0x02` OUT and `0x82` IN.
5. **`detect_printer.sh` scanner overclaiming:** Reports `Supported (ricoh-scan / RtScan USB)` for SP 150SU, SP 200SF, SP 230SF, SP 310SF, even though `ricoh_usb_scanner.c` only accepts `05ca:044f`, `05ca:042c`, and `05ca:0448`.
6. **Queue name mismatch in `uninstall.sh`:** `setup.sh` creates `Lenovo_LHPL_Printer`, while `uninstall.sh` tries to delete `Lenovo_LJ2268_LHPL`. Also misses `/usr/bin/ricoh-scan` and AirPrint service files.
7. **Dead code stubs:** `scanner/ricoh_runtime.c` contains `ricoh_legacy_cups_path_enabled()` and `ricoh_legacy_cups_jobs_active()`, both returning `0`.
8. **Duplicated filter logic:** `rastertoricohddst.c` and `rastertoricohjbig.c` duplicate `Buf`, `count_dots`, `pad_to_page`, and 1-bit color conversion.

---

## 6. Security & Reliability Findings

### Critical / High
1. **`Dockerfile` insecure network/admin defaults:** `Port 631` with `Allow All` on `/`, `/admin`, `/admin/conf`, `ServerAlias *`, and hardcoded credentials `cupsadmin:cupsadmin`.
2. **`web_interface.py` XSS & missing CSRF / auth / upload limits:** Raw HTML f-string interpolation (`{{ content | safe }}`) for job titles, printer names, URIs; no CSRF tokens; hardcoded `FLASK_SECRET_KEY`; binds `0.0.0.0:5000`; no `MAX_CONTENT_LENGTH`.
3. **`web_interface.py` PostScript injection & predictable temp files:** `print_test_page` interpolates `printer_name` unescaped into PostScript and uses `/tmp/ricoh_test_<ts>.ps`; `/api/scan` and `/api/report-unsupported` use predictable `/tmp/*_<pid>.*` names.
4. **`rastertoricohlhpl.c` PJL injection:** `argv[2]` (`user`) and `argv[3]` (`title`) are written straight into `@PJL SET JOBATTR=USR:%s` / `DOC:%s` without stripping CR/LF/control bytes.
5. **C filter integer overflows & unchecked raster layouts:** `rastertoricohddst.c`, `rastertoricohjbig.c`, and `rastertoricohlhpl.c` lack overflow checks on `stride * h`, `w * h`, `total_h * out_bpl`, buffer growth, and lack `cupsBytesPerLine` / `bpp` validation and `cupsRasterReadPixels` short-read checks.
6. **`scanner/ricoh_runtime.c` world-writable lock file:** Opens `/tmp/com.ricoh.sp210su.device.lock` with mode `0666` (local DoS risk).
7. **`detect_printer.sh` unredacted serials & JSON injection:** `--report` outputs raw CUPS URIs containing `serial=...` and `ioreg` strings; `--json` interpolates shell vars directly into JSON.

### Medium
8. **`setup.sh` non-idempotent & shares by default:** Calls `lpadmin -x` before re-adding, registers placeholder `usb://RICOH/SP%20200%20DDST` when nothing is attached, enables `printer-is-shared=true` silently, lacks `--dry-run` and install manifest.
9. **`enable_network_printing.sh` unsafe defaults & minor bugs:** Runs `cupsctl --remote-any` without opt-in flag; unescaped XML interpolation; predictable `/tmp/ricoh_airprint.{log,err}`; `--printer` lacks arg-count check (`set -u` crash); `--disable` does not reload Avahi; `detect_printer` misses `Lenovo_LHPL_Printer`.
10. **`rastertoricohgdi.c` minor bounds gaps:** `cupsHeight > UINT16_MAX` truncates silently; `RICOH_OUTPUT_FILE` opened without `O_NOFOLLOW`.
11. **`test_prints/dissect_stream.py` robustness:** Unchecked `data[offset:offset+64]`/`+32` slicing in `dissect_gdi` and unguarded `int()` on `IMAGELEN` in `dissect_ddst`.
12. **External CDN dependency in `web_interface.py`:** Loads Google Fonts over HTTPS (breaks offline-first principle).

---

## 7. Baseline Test Results (Pre-Change)

- `cupstestppd -W filters ppd/*.ppd`: **PASS** (9 PPDs; 4 non-fatal `HalfLetter`/`16K*` naming warnings in `ricoh-sp210su.ppd`).
- `make test-gdi`: **PASS**
- `make test-scanner`: **PASS** (mocked transport/sink/lock; no hardware).
- `make test-coverage`: **PASS** (98.43% DDST, 98.23% JBIG, 95.60% LHPL; avg 97.42%).
- `make test-os`: **PASS** (8/8 checks across `gcc`/`clang`/`cc`, GNU `make`, `bmake`, staged `DESTDIR`, shell syntax, PPDs, wire outputs).
- `make test-network`: Not run (mutates/depends on live local CUPS queue).

---

## 8. Dependency & Licence Audit

| Component | Licence | Notes |
| :--- | :--- | :--- |
| Project code (`rastertoricoh*.c`, `gdi/`, `scanner/`, scripts) | MIT | `LICENSE` |
| System/external `libcups`, `libcupsimage` | Apache-2.0 (CUPS 2.x/3.x) | Dynamically linked |
| System/external `libjbig` (`jbigkit`) | **GPL-2.0+** | Dynamically linked on Linux, statically linked on macOS Homebrew |
| **Vendored `jbig/jbig85.c`, `jbig/jbig_ar.c`, `jbig/*.h`** | **GPL (`JBG85_LICENCE "GPL"`)** | **Important:** Vendored inside MIT repo and compiled directly into `rastertoricohlhpl`. Clarify dual/combined distribution obligations before redistributing binaries as MIT-only. |
| Optional `libusb-1.0` (`ricoh-scan`) | LGPL-2.1+ | Not installed in local audit env |
| Python `requirements.txt` (`Flask`, `Werkzeug`, `Jinja2`, `pycups`, `qrcode`, etc.) | BSD-3-Clause / GPL-2.0+ (`pycups`) | Confirm `pycups` GPL obligation for packaged appliances |
| `ricoh_capture.pcap` | Unspecified provenance | Needs provenance & redaction review |

---

## 9. Minimal, Risk-Ranked Refactoring Sequence

1. **P0 — C core & security hardening** (no wire-format changes): integer overflow guards, layout validation, short-read checks, PJL sanitization, safe `ricoh_runtime.c` lock path, hardened `Dockerfile` & `web_interface.py`.
2. **P0 — Device registry & honest evidence labels:** `registry/devices.json`, schema validation, `SUPPORTED_MODELS.md`, accurate `detect_printer.sh` JSON escaping & redaction.
3. **P0 — Installer & uninstaller hardening:** `--dry-run`, install manifest, loopback/unshared defaults, queue fix in `uninstall.sh`, XML escaping & `--lan` opt-in in `enable_network_printing.sh`.
4. **P1 — Shared `libricohwire` & diagnostics:** `src/libricohwire/` (`ricoh_error.h`, `device_quirks.c`, `ricoh_common.c`), `ricoh-probe` CLI, `tools/driverctl.py` (diagnose/report/capture), golden-fixture & ASan/UBSan + fuzz harness.
5. **P1 — Experimental PAPPL & SANE adapters:** `src/pappl/ricoh_pappl.c` and `src/sane/ricohrtscan.c` cleanly gated behind optional system deps (`libpappl`, `sane-backends`).
6. **P2 — Appliance, packaging & community templates:** `docker-compose.yml`, systemd/udev templates, PKGBUILD/RPM/Homebrew formulas, `.github/ISSUE_TEMPLATE/hardware-report.yml`.

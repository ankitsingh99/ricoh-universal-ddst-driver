# Security Threat Model

## Assets
- User print jobs and scanned documents (in transit, spool, temporary files, output paths).
- Local device identity and USB handles (serial numbers considered private for public reports).
- CUPS configuration, print queues, and system service units.
- Web management interface and local REST API (`/api/v1/*`).
- Local network discovery (`_ipp._tcp`, future `_uscan._tcp`) and firewall posture.

## Primary Threats & Controls

| Threat | Control |
| :--- | :--- |
| Malformed raster input causing heap overflow / OOB read | Explicit integer-overflow checks, `bpp`/`cupsBytesPerLine` validation, short-read aborts, `ASan`/`UBSan` + parser fuzz harness |
| PJL / PostScript injection via job metadata | Strip CR/LF/control chars in `rastertoricohlhpl.c`; escape PostScript parentheses/backslashes in `web_interface.py` |
| XSS / CSRF / unauthenticated LAN admin in Web UI | `markupsafe.escape` everywhere, per-session CSRF tokens, random runtime secret key, `127.0.0.1` default bind, 50 MB upload cap |
| Path traversal / predictable temp files | `tempfile.mkstemp` + `finally` cleanup in Python; unlinked `0600` temp files in `ricoh_runtime.c`; per-user lock file (`0600`) |
| Silent LAN exposure (`cupsd`, Docker, mDNS) | `setup.sh` sets `printer-is-shared=false` by default; `enable_network_printing.sh` requires `--lan` for `--remote-any`; `docker-compose.yml` binds `127.0.0.1:631`; `Dockerfile` removes default `cupsadmin:cupsadmin` password |
| Serial number / path leakage in bug reports | `detect_printer.sh --report`, `ricoh-probe --sanitize`, and `driverctl diagnose` redact serials and home paths by default |
| Duplicate printouts after ambiguous mid-job disconnect | Documented `outcome_unknown` state in gateway design (`ADR-0001`); never auto-retry partially transmitted jobs silently |
| Malicious capture files | Read-only bounds-checked parser in `tools/driverctl.py` and `test_prints/dissect_stream.py` |

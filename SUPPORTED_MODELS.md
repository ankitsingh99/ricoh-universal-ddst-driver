# Supported Models & Evidence Matrix

Evidence levels follow [`docs/compatibility/DEVICE_REGISTRY.md`](docs/compatibility/DEVICE_REGISTRY.md):
- `E4_INDEPENDENTLY_REPRODUCED`: Independently reproduced by a second physical tester.
- `E3_PHYSICALLY_VERIFIED`: Reproducible physical print/scan test with OS, connection & evidence recorded.
- `E2_COMMUNITY_REPORTED`: Community report present; details incomplete or not yet independently reproduced.
- `E1_PROTOCOL_INFERRED`: Implementation/spec/mock tests exist; no physical report recorded.
- `E0_UNVERIFIED`: Family/OEM candidate only.

Machine-readable source of truth: [`registry/devices.json`](registry/devices.json) (`schema_version: 2`).

| Model | USB VID:PID | Protocol | Print Evidence | Scan Evidence | Duplex | Verified By / Reference |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Lenovo LJ2268** | `17ef:5439` | LHPL (`rastertoricohlhpl`) | `E4_INDEPENDENTLY_REPRODUCED` | `unsupported` | manual | `@glamic` (macOS ARM64, PR `#7`), `@keithubyte` (Ubuntu 26.04 x86_64, `#9`) |
| **Ricoh SP 200** | `unknown` | DDST (`rastertoricohddst`) | `E3_PHYSICALLY_VERIFIED` | `unsupported` | manual | `@ankitsingh99` (macOS Apple Silicon & Linux USB) |
| **Ricoh SP 203SFNw** | `unknown` | DDST (`rastertoricohddst`) | `E3_PHYSICALLY_VERIFIED` | `E0_UNVERIFIED` | manual | `@o-sokhan` (macOS USB, PR `#2`–`#6`) |
| **Ricoh SP 150 / SP 150SU** | `unknown` | LHPL (`rastertoricohlhpl`) | `E2_COMMUNITY_REPORTED` | `E0_UNVERIFIED` | manual | `@maxrys` (issue `#1`) |
| **Ricoh SP 100 / 100SU** | `05ca:042c` (SU) | DDST / RtScan | `E1_PROTOCOL_INFERRED` | `E1_PROTOCOL_INFERRED` | manual | Mock scanner tests only; no physical scan |
| **Ricoh SP 110 / 111 / 112** | `05ca:0448` (SU) | DDST / RtScan | `E1_PROTOCOL_INFERRED` | `E1_PROTOCOL_INFERRED` | manual | Mock scanner tests only; no physical scan |
| **Ricoh SP 210 / 211 / 212 / 213 / 220** | `unknown` | DDST | `E1_PROTOCOL_INFERRED` | `E0_UNVERIFIED` | manual | Protocol spec only |
| **Ricoh SP 210SU–213SU MFP** | `05ca:044f` | Binary GDI / RtScan | `E1_PROTOCOL_INFERRED` | `E1_PROTOCOL_INFERRED` | manual | Mock GDI & scanner tests only; no physical scan |
| **Ricoh Aficio SP C240SF** | `unknown` (TCP 9100) | Binary GDI (1200×600 variant) | `E1_PROTOCOL_INFERRED` | `E0_UNVERIFIED` | unknown | Issue `#10` (`@puntopaz` Windows `.prn` prints via `nc 9100`; driver variant not yet tested) |
| **Ricoh SP 230DNw / 230SFNw** | `unknown` | DDST | `E1_PROTOCOL_INFERRED` | `E0_UNVERIFIED` | candidate | Protocol spec only |
| **Ricoh SP 310 / 311 / 325 / 3710** | `unknown` | DDST | `E1_PROTOCOL_INFERRED` | `E0_UNVERIFIED` | candidate | Protocol spec only |
| **Lenovo LJ2208 / M7208 / M7268 / M100D / L100D** | `unknown` | LHPL | `E0_UNVERIFIED` | `E0_UNVERIFIED` | unknown | OEM candidate only |
| **Gestetner / Lanier / Savin / Nashuatec / Rex-Rotary / NRG / Infotec** | `unknown` | DDST / LHPL | `E0_UNVERIFIED` | `E0_UNVERIFIED` | unknown | Investigation targets only |

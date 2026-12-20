# Supported Models & Evidence Matrix

Support labels are strictly evidence-backed:
- `verified`: physical print or scan test reported on the exact model.
- `implemented_unverified`: protocol filter/profile exists; no exact-model physical report recorded.
- `protocol_candidate`: OEM or family candidate requiring capture/hardware confirmation.
- `experimental`: partial or unverified implementation.
- `unsupported`: out of scope or known unsupported.
- `unknown`: insufficient evidence.

Machine-readable source of truth: [`registry/devices.json`](registry/devices.json).

| Model | USB VID:PID | Protocol | Print Status | Scan Status | Duplex | Verified By / Reference |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Ricoh SP 200** | `unknown` (not hardcoded) | DDST (`rastertoricohddst`) | `verified` | `unsupported` | manual | Maintainer (macOS Apple Silicon & Linux USB) |
| **Ricoh SP 203SFNw** | `unknown` | DDST (`rastertoricohddst`) | `verified` | `unknown` | manual | `@o-sokhan` (macOS USB, PR `#2`–`#6`) |
| **Ricoh SP 150 / SP 150SU** | `unknown` | LHPL (`rastertoricohlhpl`) | `verified` | `unknown` | manual | `@maxrys` (issue `#1`) |
| **Lenovo LJ2268** | `17ef:5439` | LHPL (`rastertoricohlhpl`) | `verified` | `unsupported` | manual | `@glamic` (macOS ARM64), `@keithubyte` (Ubuntu 26.04 x86_64, issue `#9`) |
| **Ricoh SP 100 / 100e / 100SF** | `unknown` | DDST (`rastertoricohddst`) | `implemented_unverified` | `unknown` | manual | Protocol extrapolation only |
| **Ricoh Aficio SP 100SU** | `05ca:042c` | DDST (`rastertoricohddst`) / RtScan (`ricoh-scan`) | `implemented_unverified` | `implemented_unverified` | manual | Mock scanner tests only; no saved physical scan |
| **Ricoh SP 110 / 111 / 112** | `unknown` | DDST (`rastertoricohddst`) | `implemented_unverified` | `unknown` | manual | Protocol extrapolation only |
| **Ricoh Aficio SP 111SU / 112SU** | `05ca:0448` | DDST (`rastertoricohddst`) / RtScan (`ricoh-scan`) | `implemented_unverified` | `implemented_unverified` | manual | Mock scanner tests only; no saved physical scan |
| **Ricoh SP 210 / 211 / 212 / 213 / 220** | `unknown` | DDST (`rastertoricohddst`) | `implemented_unverified` | `unknown` | manual | Protocol extrapolation only |
| **Ricoh SP 210SU / 211SU / 212SU / 213SU** | `05ca:044f` | Binary GDI (`rastertoricohgdi`) / RtScan (`ricoh-scan`) | `implemented_unverified` | `implemented_unverified` | manual | Clean-room implementation + mock tests; no saved physical scan |
| **Ricoh SP 230DNw / 230SFNw** | `unknown` | DDST (`rastertoricohddst`) | `implemented_unverified` | `unknown` | candidate | Protocol extrapolation only |
| **Ricoh SP 310 / 311 / 325 / 3710** | `unknown` | DDST (`rastertoricohddst`) | `implemented_unverified` | `unknown` | candidate | Protocol extrapolation only |
| **Lenovo LJ2208 / M7208 / M7268 / M100D / L100D** | `unknown` | LHPL (`rastertoricohlhpl`) | `protocol_candidate` | `unknown` | unknown | Unverified OEM candidates |
| **Gestetner / Lanier / Savin / Nashuatec / Rex-Rotary / NRG / Infotec** | `unknown` | DDST / LHPL | `protocol_candidate` | `unknown` | unknown | Investigation targets only |

> **Important:** Do not promote any `implemented_unverified` or `protocol_candidate` model to `verified` without a submitted report matching [`docs/hardware/TEST_REPORT_TEMPLATE.md`](docs/hardware/TEST_REPORT_TEMPLATE.md).

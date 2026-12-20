# Compatibility Guide

For the full exact-model matrix and evidence references, see [`SUPPORTED_MODELS.md`](../SUPPORTED_MODELS.md) and the machine-readable registry [`registry/devices.json`](../registry/devices.json).

## Classification Rules

| Label | Meaning | Safe to Auto-Install? |
| :--- | :--- | :--- |
| `verified` | Physical print or scan test passed on exact model with recorded OS, arch, connection, and contributor | Yes (with user review) |
| `implemented_unverified` | Native encoder/PPD/scanner target exists; no exact-model physical test recorded yet | Confirm with user |
| `protocol_candidate` | External or family resemblance suggests a protocol match; insufficient proof | **No** — requires confirmation |
| `experimental` | Partial or unstable implementation | **No** — opt-in only |
| `unsupported` | Tested non-working or outside scope | **No** |
| `unknown` | Insufficient evidence | **No** |

## Validating the Registry

```bash
python3 tests/test_registry.py
```

## Contributing a Hardware Test Report

1. Run `python3 tools/driverctl.py diagnose --redact` (or `./detect_printer.sh --report`).
2. Review the redacted report — confirm serial numbers, usernames, and document names are absent.
3. Submit using the **Hardware Verification Report** GitHub Issue Template (`.github/ISSUE_TEMPLATE/hardware-report.yml`) or attach a report following [`docs/hardware/TEST_REPORT_TEMPLATE.md`](hardware/TEST_REPORT_TEMPLATE.md).

# Ricoh RtScan USB Scanner Protocol Specification

> **Evidence Key:** `source-code confirmed` (verified in `scanner/*.c`), `descriptor confirmed` (USB descriptor dump — none recorded yet), `capture confirmed` (USB capture — none recorded yet), `inferred`.

## 1. USB Identity & Endpoints

| Field | Value | Evidence |
| :--- | :--- | :--- |
| Vendor ID | `0x05ca` | `source-code confirmed` (`scanner/ricoh_usb_scanner.c:9`) |
| Product IDs | `0x044f` (SP 210SU–213SU), `0x042c` (SP 100SU), `0x0448` (SP 111SU/112SU) | `source-code confirmed` (`scanner/ricoh_usb_scanner.c:14-18`) |
| Interface | `1` (`RICOH_SCAN_INTERFACE`) | `source-code confirmed` (`scanner/ricoh_usb_scanner.c:10`) |
| Bulk OUT Endpoint | `0x02` (`RICOH_SCAN_EP_OUT`) | `source-code confirmed` (`scanner/ricoh_usb_scanner.c:11`) |
| Bulk IN Endpoint | `0x82` (`RICOH_SCAN_EP_IN`) | `source-code confirmed` (`scanner/ricoh_usb_scanner.c:12`). Earlier docs mistakenly wrote `0x81`. |

## 2. Opcodes (32-bit Little-Endian on EP `0x02` OUT)

| Opcode | Name | Direction / Expected Reply | Evidence |
| :--- | :--- | :--- | :--- |
| `0x01` | `RICOH_OP_GET_STATUS` | 4B OUT → 1–8B IN | `source-code confirmed` (`ricoh_scanner.c:133-155`) |
| `0x02` | `RICOH_OP_GET_PARAMETER` | 4B OUT → 36B IN (`9 × uint32 LE`) | `source-code confirmed` (`ricoh_scanner.c:163-199`) |
| `0x03` | `RICOH_OP_SET_PARAMETER` | 4B OUT + 32B parameter block (write-only) | `source-code confirmed` (`ricoh_protocol.c:45-96`) |
| `0x04` | `RICOH_OP_START_SCAN` | 4B OUT (write-only), followed by bulk IN pixel stream | `source-code confirmed` (`ricoh_protocol.c:101-105`) |
| `0x05` | `RICOH_OP_STOP_SCAN` | 4B OUT (write-only) | `source-code confirmed` (`ricoh_protocol.c:107-111`) |
| `0x09` | `RICOH_OP_SET_LUT` | 6B `{0x09,0,0,0,0,4}` + 3072B LUT (3 × 1024B linear `sample/4`, write-only) | `source-code confirmed` (`ricoh_protocol.c:66-98`) |

## 3. Timeouts & Transfer Sizing

- Command timeout: `8000 ms` (`RICOH_COMMAND_TIMEOUT_MS`)
- First scan read timeout: `60000 ms` (`RICOH_FIRST_READ_TIMEOUT_MS`)
- Subsequent read timeout: `6000 ms` (`RICOH_SCAN_READ_TIMEOUT_MS`)
- Drain timeout / reads: `250 ms` × max `64` (`RICOH_DRAIN_TIMEOUT_MS`, `RICOH_DRAIN_READS`)
- Bulk chunk size: `65536` bytes (`RICOH_TRANSFER_SIZE`)

## 4. Measured Strides & Decoding

- 300 DPI Gray: `raw_stride = 2552`, `pixel_width = 2550` (inferred from `ricoh_image.c` & `ricoh_protocol.c`)
- 600 DPI Gray: `raw_stride = 5100`
- 300 DPI Color (RGB): `raw_stride = 7652`
- 600 DPI Color (RGB): `raw_stride = 15300`
- Row inversion: reverse row order and pixels within each row while preserving RGB channel order (`scanner/README.md`).

## 5. Recovery Sequence

On failed preflight readiness or post-start error:
1. Clear endpoint halts (`0x02` and `0x82`).
2. Write-only `STOP_SCAN` (`0x05`).
3. Bounded IN drain (`250 ms` × up to 64 reads).
4. Clear endpoint halts again.
5. USB device reset **only** if normal recovery fails.

## 6. Physical Validation Status

**No physical scan from real hardware has been saved/reported yet (`E1_PROTOCOL_INFERRED`).** All current verification is mock-based (`make test-scanner`).

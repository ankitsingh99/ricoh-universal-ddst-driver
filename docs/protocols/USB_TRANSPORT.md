# USB Transport & Mock Abstraction

- **CUPS Print Filters:** Stream protocol bytes to `stdout` (CUPS owns the USB backend transport).
- **Diagnostics / Discovery:** Read-only enumeration via CUPS USB backend, macOS `ioreg`, or Linux `/sys/bus/usb/devices`; never sends protocol probes.
- **Scanner (`scanner/ricoh_usb_scanner.c`):** Uses `libusb-1.0` via injected `RicohUsbOps` table (interface `1`, EP `0x02` OUT / `0x82` IN).
- **Mock Transport (`src/libricohwire/common/ricoh_mock_transport.c`):** Supports scripted responses, partial reads/writes, timeouts, disconnects, invalid endpoint errors, and deterministic trace logging for hardware-free integration tests.

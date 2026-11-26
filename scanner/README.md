# Ricoh scanner library

`libricohscanner.a` implements the verified SP 210SU RtScan transaction as a
reusable, callback-driven C library. `ricoh-scan` contains argument parsing,
signal flags, libusb setup, terminal output, and no scan policy.

## Public API

Include `ricoh_scanner.h` and initialize a `RicohScanner` with:

- `RicohTransportOps`: open/close, bulk read/write, halt clearing, reset, and
  an injectable delay.
- `RicohScanSinkOps`: begin, sequential raw writes, positioned raw reads,
  final writes, commit, and abort. This boundary lets an app or service own
  its storage without a full-image allocation.
- `RicohLockOps`: bounded acquisition and release for whole-device
  serialization.
- `RicohScanCallbacks`: cancellation polling and structured progress.

Call `ricoh_scanner_scan`, `ricoh_scanner_probe`, or
`ricoh_scanner_recover`. Every call returns `RicohScanResult`, including a
`RicohResultCode`, terminal `RicohScanState`, measured layout, byte count,
underlying system code, and recovery outcome. Result/state strings contain
no path, serial number, user, or scan-content data.

The production adapters are:

- `ricoh_usb_scanner.*`: libusb discovery and error mapping.
- `ricoh_runtime.*`: secure temporary storage, positioned reads, atomic file
  commit, and the shared advisory device lock.
- `ricoh_scan.c`: compatible `status`, `scan`, and `reset` CLI syntax.
  `scan` requires `-o FILE` unless `--stdout-unsafe` is set.

## State and recovery behavior

The scan path is explicit:

`validating -> locking -> opening -> checking -> preparing-output ->
configuring -> starting -> scanning -> stopping -> draining -> finalizing ->
complete`

A failed readiness check gets one bounded recovery sequence:

`clear halts -> write-only StopScan -> bounded drain -> clear halts`

A USB reset is attempted only when that normal recovery sequence fails.
Failures after setup or StartScan run the same stop/drain path before the
transport and lock are released. Cancellation is a polled request; signal
handlers in the CLI only set a `sig_atomic_t` flag.

The library never retries a started image because silently combining bytes
from two physical scans would corrupt the page. Retry is limited to preflight
readiness; a failed or cancelled image returns a structured result so the
caller can explicitly start a new scan.

## Storage guarantees

Raw USB chunks are appended to an unlinked, mode-0600 unique temporary file.
After all expected bytes arrive and the device is stopped, one raw row is
read at a time in reverse row order; pixels in that row are reversed while
RGB channel order remains unchanged. A named destination is written to a
mode-0600 temporary file in the destination directory, fsynced, and renamed
atomically. Existing destinations are untouched unless commit succeeds.

Output to standard output remains supported, but standard streams cannot
offer atomic rename semantics. No scan bytes are written to standard output
until acquisition has completed successfully.

## Tests

`make test-scanner` uses injected fake transport/storage/lock objects and no
hardware. It checks all four measured 300/600-dpi gray/RGB layouts and every
output row orientation, protocol/state transitions, recovery, short and
overflow transfers, timeout, detach, busy/missing/access errors,
cancellation boundaries, disk-full and I/O failures, partial cleanup,
atomic file commit, and advisory-lock contention.

`make test-sanitizers` runs the core scanner and storage suites with Address
Sanitizer and UndefinedBehaviorSanitizer.

#!/usr/bin/env bash
# Run ASan + UBSan over libricohwire, GDI, scanner core, and parser fuzz harness.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$SCRIPT_DIR"
CC="${CC:-clang}"
SAN_FLAGS="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Wall -Wextra"
export UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1"
TMP_DIR="$(mktemp -d -t ricoh_san_XXXXXX)"
trap 'rm -rf "$TMP_DIR"' EXIT

echo "[1/5] Sanitizing libricohwire unit tests..."
$CC $SAN_FLAGS -Isrc/libricohwire/include \
    tests/unit/test_ricohwire.c \
    src/libricohwire/common/ricoh_common.c \
    src/libricohwire/common/device_quirks.c \
    -o "$TMP_DIR/test_ricohwire"
"$TMP_DIR/test_ricohwire"

echo "[2/5] Sanitizing core platform (raster, job FSM, mock USB, scanner core)..."
$CC $SAN_FLAGS -Isrc/libricohwire/include -Isrc/scan -Iscanner \
    tests/unit/test_core_platform.c \
    src/libricohwire/common/ricoh_common.c \
    src/libricohwire/common/device_quirks.c \
    src/libricohwire/common/ricoh_raster.c \
    src/libricohwire/common/ricoh_job.c \
    src/libricohwire/common/ricoh_mock_transport.c \
    src/scan/scanner_core.c \
    -o "$TMP_DIR/test_core_platform"
"$TMP_DIR/test_core_platform"

echo "[3/5] Sanitizing parser fuzz smoke harness..."
$CC $SAN_FLAGS -Isrc/libricohwire/include -I. \
    tests/fuzz/fuzz_parsers.c \
    src/libricohwire/common/ricoh_common.c \
    src/libricohwire/common/device_quirks.c \
    gdi/ricoh_gdi.c \
    -o "$TMP_DIR/fuzz_parsers"
"$TMP_DIR/fuzz_parsers"

echo "[4/5] Sanitizing Binary GDI unit tests..."
$CC $SAN_FLAGS -Igdi tests/test_unit_gdi.c gdi/ricoh_gdi.c -o "$TMP_DIR/test_unit_gdi"
"$TMP_DIR/test_unit_gdi"

echo "[5/5] Sanitizing scanner core & runtime tests..."
$CC $SAN_FLAGS -Iscanner tests/scanner/test_ricoh_scanner.c scanner/ricoh_scanner.c scanner/ricoh_protocol.c -o "$TMP_DIR/scan_core"
"$TMP_DIR/scan_core"
$CC $SAN_FLAGS -Iscanner tests/scanner/test_ricoh_runtime.c scanner/ricoh_runtime.c -o "$TMP_DIR/scan_rt"
"$TMP_DIR/scan_rt"
$CC $SAN_FLAGS -Iscanner tests/scanner/test_ricoh_image.c scanner/ricoh_image.c -o "$TMP_DIR/scan_img"
"$TMP_DIR/scan_img"

echo "[PASS] All ASan/UBSan checks passed."

#!/usr/bin/env bash
# Run ASan + UBSan over libricohwire, GDI, scanner core, and parser fuzz harness.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$SCRIPT_DIR"
CC="${CC:-clang}"
SAN_FLAGS="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Wall -Wextra"
TMP_DIR="$(mktemp -d -t ricoh_san_XXXXXX)"
trap 'rm -rf "$TMP_DIR"' EXIT

echo "[1/4] Sanitizing libricohwire unit tests..."
$CC $SAN_FLAGS -Isrc/libricohwire/include \
    tests/unit/test_ricohwire.c \
    src/libricohwire/common/ricoh_common.c \
    src/libricohwire/common/device_quirks.c \
    -o "$TMP_DIR/test_ricohwire"
"$TMP_DIR/test_ricohwire"

echo "[2/4] Sanitizing parser fuzz smoke harness..."
$CC $SAN_FLAGS -Isrc/libricohwire/include -I. \
    tests/fuzz/fuzz_parsers.c \
    src/libricohwire/common/ricoh_common.c \
    src/libricohwire/common/device_quirks.c \
    gdi/ricoh_gdi.c \
    -o "$TMP_DIR/fuzz_parsers"
"$TMP_DIR/fuzz_parsers"

echo "[3/4] Sanitizing Binary GDI unit tests..."
$CC $SAN_FLAGS -Igdi tests/test_unit_gdi.c gdi/ricoh_gdi.c -o "$TMP_DIR/test_unit_gdi"
"$TMP_DIR/test_unit_gdi"

echo "[4/4] Sanitizing scanner core & runtime tests..."
$CC $SAN_FLAGS -Iscanner tests/scanner/test_ricoh_scanner.c scanner/ricoh_scanner.c scanner/ricoh_protocol.c -o "$TMP_DIR/scan_core"
"$TMP_DIR/scan_core"
$CC $SAN_FLAGS -Iscanner tests/scanner/test_ricoh_runtime.c scanner/ricoh_runtime.c -o "$TMP_DIR/scan_rt"
"$TMP_DIR/scan_rt"
$CC $SAN_FLAGS -Iscanner tests/scanner/test_ricoh_image.c scanner/ricoh_image.c -o "$TMP_DIR/scan_img"
"$TMP_DIR/scan_img"

echo "[PASS] All ASan/UBSan checks passed."

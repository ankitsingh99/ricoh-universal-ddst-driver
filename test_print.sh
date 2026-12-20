#!/usr/bin/env bash
# ==============================================================================
# Ricoh Universal Driver Suite (DDST & LHPL) - Test Print Script
# Compatible with Linux, FreeBSD, OpenBSD, NetBSD, macOS, and Unix
# ==============================================================================

set -euo pipefail

AUTO_YES=0
PRINTER_NAME=""
while [ "$#" -gt 0 ]; do
    case "$1" in
        --yes|-y) AUTO_YES=1 ;;
        --help|-h)
            echo "Usage: $(basename "$0") [--yes] [printer-queue-name]"
            exit 0
            ;;
        *) PRINTER_NAME="$1" ;;
    esac
    shift
done

if [ -z "$PRINTER_NAME" ]; then
    PRINTER_NAME=$(lpstat -p 2>/dev/null | grep -iE "Ricoh|Lenovo" | awk '{print $2}' | head -1 || true)
fi

if [ -z "$PRINTER_NAME" ]; then
    echo "Error: No Ricoh/Lenovo queue found. Pass a queue name explicitly: $0 <queue>"
    exit 1
fi

echo "Target printer queue: '$PRINTER_NAME'"
echo "Checking printer '$PRINTER_NAME' status..."
lpstat -p "$PRINTER_NAME" -l 2>/dev/null || echo "Warning: Printer queue '$PRINTER_NAME' not found or CUPS not running."

if [ "$AUTO_YES" -ne 1 ] && [ -t 0 ]; then
    read -r -p "Send 1 physical test page to '$PRINTER_NAME'? [y/N] " REPLY
    case "$REPLY" in
        [Yy]*) ;;
        *) echo "Cancelled."; exit 0 ;;
    esac
fi

echo ""
echo "Sending single test print page to '$PRINTER_NAME'..."

{
  echo "=================================================="
  echo "      Ricoh Universal Driver Test Page            "
  echo "=================================================="
  echo ""
  echo "  Timestamp : $(date)"
  echo "  Platform  : $(uname -s) ($(uname -m))"
  echo "  Printer   : $PRINTER_NAME"
  echo "  Driver    : Native Universal CUPS Filter"
  echo ""
  echo "  If you can read this, your Ricoh driver"
  echo "  is functioning properly on your system."
  echo ""
  echo "=================================================="
} | lpr -P "$PRINTER_NAME"

echo "[OK] Print job submitted. Checking queue..."
sleep 1
lpstat -o "$PRINTER_NAME" 2>/dev/null || lpstat -o 2>/dev/null || true

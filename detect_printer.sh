#!/usr/bin/env bash
# ==============================================================================
# Ricoh Universal DDST/GDI/LHPL Driver Suite - Auto Printer Model Detection Utility
# Inspects USB buses, IEEE 1284 Device IDs, and CUPS discovery backends to
# identify connected Ricoh laser printer models and select matching protocols.
#
# Protocols:
#   - DDST (JBIG stream framing): SP 100, SP 110/111/112, SP 200, SP 210, SP 230, SP 310 (incl. Gestetner/Lanier/Savin/Nashuatec/Rex-Rotary/NRG/Infotec OEMs)
#   - LHPL (Command frame @sj/@sp/@ep): SP 150, SP 150SU, SP 150w, SP 150SUw, Lenovo LJ2268/LJ2208/M7208/M7268/M100D/L100D
#
# Usage:
#   ./detect_printer.sh            # Human-readable detection summary
#   ./detect_printer.sh --json     # Machine-readable JSON output
#   ./detect_printer.sh --quiet    # Pipe-delimited output
#   ./detect_printer.sh --report   # Generate pre-filled GitHub issue + logs for unsupported printers
#   ./detect_printer.sh --submit   # Directly submit GitHub issue via 'gh' CLI (if authenticated)
#
# SPDX-License-Identifier: MIT
# ==============================================================================

set -euo pipefail

MODE="human"
SUBMIT_ISSUE=0
SANITIZE=1
REPORT_FILE="unsupported_printer_report.md"
while [ "$#" -gt 0 ]; do
    case "$1" in
        --json) MODE="json" ;;
        --quiet|-q) MODE="quiet" ;;
        --report) MODE="report" ;;
        --submit) MODE="report"; SUBMIT_ISSUE=1 ;;
        --sanitize) SANITIZE=1 ;;
        --no-sanitize) SANITIZE=0 ;;
        --output|-o)
            shift
            REPORT_FILE="${1:-unsupported_printer_report.md}"
            ;;
    esac
    shift
done

redact_text() {
    if [ "$SANITIZE" -eq 1 ]; then
        sed -E 's/([Ss][Ee][Rr][Ii][Aa][Ll]=)[^&[:space:]]+/\1<REDACTED>/g; s/("USB Serial Number" = ")[^"]+"/\1<REDACTED>"/g; s|/Users/[^/ ]+|/Users/<redacted>|g; s|/home/[^/ ]+|/home/<redacted>|g'
    else
        cat
    fi
}

KNOWN_OEM_REGEX="ricoh|gestetner|lanier|savin|nashuatec|rex[- ]?rotary|nrg|infotec|lenovo.*(LJ2268|LJ2208|M7208|M7268|M100D|L100D)"
LENOVO_LHPL_REGEX="LJ2268|LJ2208|M7208|M7268|M100D|L100D"

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OS="$(uname -s)"

# Temporary discovery accumulator
DETECTED_URI=""
DETECTED_MODEL=""
DETECTED_PROTOCOL=""
DETECTED_PPD=""
DETECTED_QUEUE=""
DETECTED_FILTER=""
DETECTED_SOURCE=""
DETECTED_SCANNER="None"
DETECTED_SUPPORT_STATUS="unknown"
DETECTED_SCAN_STATUS="unknown"

# ------------------------------------------------------------------------------
# Discovery Layer 1: Query CUPS USB Backend directly for IEEE 1284 Device ID
# ------------------------------------------------------------------------------
query_cups_backend() {
    local backend=""
    for b in "/usr/libexec/cups/backend/usb" \
             "/usr/lib/cups/backend/usb" \
             "/usr/local/libexec/cups/backend/usb" \
             "/usr/pkg/libexec/cups/backend/usb"; do
        if [ -x "$b" ]; then
            backend="$b"
            break
        fi
    done

    if [ -n "$backend" ]; then
        local out
        out=$("$backend" 2>/dev/null || true)
        if echo "$out" | grep -qiE "$KNOWN_OEM_REGEX"; then
            DETECTED_URI=$(echo "$out" | grep -iE "$KNOWN_OEM_REGEX" | head -n 1 | awk '{print $2}')
            DETECTED_SOURCE="CUPS USB Backend ($backend)"
            return 0
        fi
    fi
    return 1
}

# ------------------------------------------------------------------------------
# Discovery Layer 2: macOS IORegistry USB scan (Instantaneous)
# ------------------------------------------------------------------------------
query_macos_usb() {
    if [ "$OS" = "Darwin" ] && command -v ioreg >/dev/null 2>&1; then
        local ioreg_out
        ioreg_out=$(ioreg -p IOUSB -l -w 0 2>/dev/null || true)
        # Ricoh USB Vendor ID is 1482 (0x05ca)
        if echo "$ioreg_out" | grep -qiE "1482|0x05ca|ricoh|gestetner|lanier|savin|nashuatec|nrg|infotec|lenovo"; then
            local model_match
            model_match=$(echo "$ioreg_out" | grep -i -E "\"USB Product Name\" = \"((Ricoh|Gestetner|Lanier|Savin|Nashuatec|NRG|Infotec) )?(SP[ -]?[0-9]{3}[A-Za-z]*|$LENOVO_LHPL_REGEX)\"" | head -n 1 | sed -E 's/.*"USB Product Name" = "(.*)"/\1/' || true)
            if [ -n "$model_match" ]; then
                if echo "$model_match" | grep -qiE "$LENOVO_LHPL_REGEX"; then
                    DETECTED_URI="usb://Lenovo/$(echo "$model_match" | sed 's/ /%20/g')"
                else
                    DETECTED_URI="usb://RICOH/$(echo "$model_match" | sed 's/ /%20/g')"
                fi
                DETECTED_SOURCE="macOS IOKit USB Registry"
                return 0
            fi
        fi
    fi
    return 1
}

# ------------------------------------------------------------------------------
# Discovery Layer 3: Linux /sys/bus/usb scanning
# ------------------------------------------------------------------------------
query_linux_sysfs() {
    if [ "$OS" = "Linux" ] && [ -d "/sys/bus/usb/devices" ]; then
        for dev in /sys/bus/usb/devices/*; do
            if [ -f "$dev/idVendor" ] && [ -f "$dev/product" ]; then
                local vid
                vid=$(cat "$dev/idVendor" 2>/dev/null || true)
                local prod
                prod=$(cat "$dev/product" 2>/dev/null || true)
                local pid=""
                [ -f "$dev/idProduct" ] && pid=$(cat "$dev/idProduct" 2>/dev/null || true)
                if [ "$vid" = "05ca" ] || ([ "$vid" = "17ef" ] && [ "$pid" = "5439" ]) || echo "$prod" | grep -qiE "$KNOWN_OEM_REGEX"; then
                    if ([ "$vid" = "17ef" ] && [ "$pid" = "5439" ]) || echo "$prod" | grep -qiE "$LENOVO_LHPL_REGEX"; then
                        DETECTED_URI="usb://Lenovo/$(echo "$prod" | sed 's/ /%20/g')"
                    else
                        DETECTED_URI="usb://RICOH/$(echo "$prod" | sed 's/ /%20/g')"
                    fi
                    DETECTED_SOURCE="Linux sysfs /sys/bus/usb"
                    return 0
                fi
            fi
        done
    fi
    return 1
}

# ------------------------------------------------------------------------------
# Discovery Layer 4: lpinfo USB fallback (with 2s timeout guard)
# ------------------------------------------------------------------------------
query_lpinfo() {
    if command -v lpinfo >/dev/null 2>&1; then
        local out=""
        if command -v perl >/dev/null 2>&1; then
            out=$(perl -e 'alarm 2; exec @ARGV' lpinfo -v 2>/dev/null | grep -iE "usb://(RICOH|Gestetner|Lanier|Savin|Nashuatec|NRG|Infotec)|usb://Lenovo/($LENOVO_LHPL_REGEX)" | head -n 1 || true)
        elif command -v timeout >/dev/null 2>&1; then
            out=$(timeout 2 lpinfo -v 2>/dev/null | grep -iE "usb://(RICOH|Gestetner|Lanier|Savin|Nashuatec|NRG|Infotec)|usb://Lenovo/($LENOVO_LHPL_REGEX)" | head -n 1 || true)
        fi
        if [ -n "$out" ]; then
            DETECTED_URI=$(echo "$out" | awk '{print $2}')
            DETECTED_SOURCE="CUPS lpinfo discovery"
            return 0
        fi
    fi
    return 1
}

# ------------------------------------------------------------------------------
# Model Classification & Protocol Mapping Engine
# ------------------------------------------------------------------------------
classify_model() {
    local uri="${1:-}"

    if echo "$uri" | grep -qi "SP%20210SU\|SP210SU\|SP-210SU"; then
        DETECTED_MODEL="Ricoh SP 210SU MFP"
        DETECTED_PROTOCOL="Binary GDI"
        DETECTED_FILTER="rastertoricohgdi"
        DETECTED_PPD="ppd/ricoh-sp210su.ppd"
        DETECTED_QUEUE="Ricoh_SP_210SU_GDI"
        DETECTED_SCANNER="Extrapolated (ricoh-scan / RtScan 05ca:044f; mock-tested only)"
        DETECTED_SUPPORT_STATUS="implemented_unverified"
        DETECTED_SCAN_STATUS="implemented_unverified"
    elif echo "$uri" | grep -qi "SP%20150\|SP150\|SP-150"; then
        DETECTED_MODEL="Ricoh SP 150 Series"
        DETECTED_PROTOCOL="LHPL"
        DETECTED_FILTER="rastertoricohlhpl"
        DETECTED_PPD="ppd/ricoh-sp150.ppd"
        DETECTED_QUEUE="Ricoh_SP_150_LHPL"
        DETECTED_SUPPORT_STATUS="verified"
        if echo "$uri" | grep -qi "SU"; then
            DETECTED_SCANNER="Unknown (no matching PID in ricoh_usb_scanner.c)"
            DETECTED_SCAN_STATUS="unknown"
        fi
    elif echo "$uri" | grep -qiE "LJ2268"; then
        DETECTED_MODEL="Lenovo LJ2268 (LHPL)"
        DETECTED_PROTOCOL="LHPL"
        DETECTED_FILTER="rastertoricohlhpl"
        DETECTED_PPD="ppd/ricoh-sp150.ppd"
        DETECTED_QUEUE="Lenovo_LHPL_Printer"
        DETECTED_SUPPORT_STATUS="verified"
        DETECTED_SCAN_STATUS="unsupported"
    elif echo "$uri" | grep -qiE "$LENOVO_LHPL_REGEX"; then
        DETECTED_MODEL="Lenovo LHPL Candidate (LJ2208/M7208/M7268/M100D/L100D)"
        DETECTED_PROTOCOL="LHPL"
        DETECTED_FILTER="rastertoricohlhpl"
        DETECTED_PPD="ppd/ricoh-sp150.ppd"
        DETECTED_QUEUE="Lenovo_LHPL_Printer"
        DETECTED_SUPPORT_STATUS="protocol_candidate"
        DETECTED_SCAN_STATUS="unknown"
        if echo "$uri" | grep -qiE "M7208|M7268|M100D"; then
            DETECTED_SCANNER="Unknown MFP (USB scanner capture needed)"
        fi
    elif echo "$uri" | grep -qi "SP%20100\|SP100\|SP-100"; then
        DETECTED_MODEL="Ricoh SP 100 Series"
        DETECTED_PROTOCOL="DDST"
        DETECTED_FILTER="rastertoricohddst"
        DETECTED_PPD="ppd/ricoh-sp100.ppd"
        DETECTED_QUEUE="Ricoh_SP_100_DDST"
        DETECTED_SUPPORT_STATUS="implemented_unverified"
        if echo "$uri" | grep -qi "SU"; then
            DETECTED_SCANNER="Extrapolated (ricoh-scan / RtScan 05ca:042c; mock-tested only)"
            DETECTED_SCAN_STATUS="implemented_unverified"
        fi
    elif echo "$uri" | grep -qi "SP%20111\|SP111\|SP112\|SP%20110"; then
        DETECTED_MODEL="Ricoh SP 110/111/112 Series"
        DETECTED_PROTOCOL="DDST"
        DETECTED_FILTER="rastertoricohddst"
        DETECTED_PPD="ppd/ricoh-sp111.ppd"
        DETECTED_QUEUE="Ricoh_SP_111_DDST"
        DETECTED_SUPPORT_STATUS="implemented_unverified"
        if echo "$uri" | grep -qi "SU"; then
            DETECTED_SCANNER="Extrapolated (ricoh-scan / RtScan 05ca:0448; mock-tested only)"
            DETECTED_SCAN_STATUS="implemented_unverified"
        fi
    elif echo "$uri" | grep -qi "SP%20210\|SP210\|SP211\|SP212\|SP213\|SP220"; then
        DETECTED_MODEL="Ricoh SP 210 Series"
        DETECTED_PROTOCOL="DDST"
        DETECTED_FILTER="rastertoricohddst"
        DETECTED_PPD="ppd/ricoh-sp210.ppd"
        DETECTED_QUEUE="Ricoh_SP_210_DDST"
        DETECTED_SUPPORT_STATUS="implemented_unverified"
        DETECTED_SCAN_STATUS="unknown"
    elif echo "$uri" | grep -qi "SP%20230\|SP230"; then
        DETECTED_MODEL="Ricoh SP 230 Series"
        DETECTED_PROTOCOL="DDST"
        DETECTED_FILTER="rastertoricohddst"
        DETECTED_PPD="ppd/ricoh-sp230.ppd"
        DETECTED_QUEUE="Ricoh_SP_230_DDST"
        DETECTED_SUPPORT_STATUS="implemented_unverified"
        DETECTED_SCAN_STATUS="unknown"
    elif echo "$uri" | grep -qi "SP%20310\|SP310\|SP311\|SP325\|SP3710"; then
        DETECTED_MODEL="Ricoh SP 310/325/3710 Series"
        DETECTED_PROTOCOL="DDST"
        DETECTED_FILTER="rastertoricohddst"
        DETECTED_PPD="ppd/ricoh-sp310.ppd"
        DETECTED_QUEUE="Ricoh_SP_310_DDST"
        DETECTED_SUPPORT_STATUS="implemented_unverified"
        DETECTED_SCAN_STATUS="unknown"
    elif echo "$uri" | grep -qi "SP%20203\|SP203"; then
        DETECTED_MODEL="Ricoh SP 203SFNw"
        DETECTED_PROTOCOL="DDST"
        DETECTED_FILTER="rastertoricohddst"
        DETECTED_PPD="ppd/ricoh-sp200.ppd"
        DETECTED_QUEUE="Ricoh_SP_200_DDST"
        DETECTED_SUPPORT_STATUS="verified"
        DETECTED_SCAN_STATUS="unknown"
    elif echo "$uri" | grep -qi "SP%20200\|SP200"; then
        DETECTED_MODEL="Ricoh SP 200"
        DETECTED_PROTOCOL="DDST"
        DETECTED_FILTER="rastertoricohddst"
        DETECTED_PPD="ppd/ricoh-sp200.ppd"
        DETECTED_QUEUE="Ricoh_SP_200_DDST"
        DETECTED_SUPPORT_STATUS="verified"
        DETECTED_SCAN_STATUS="unsupported"
    elif echo "$uri" | grep -qi "SP201\|SP202\|SP204"; then
        DETECTED_MODEL="Ricoh SP 201/202/204 Series"
        DETECTED_PROTOCOL="DDST"
        DETECTED_FILTER="rastertoricohddst"
        DETECTED_PPD="ppd/ricoh-sp200.ppd"
        DETECTED_QUEUE="Ricoh_SP_200_DDST"
        DETECTED_SUPPORT_STATUS="implemented_unverified"
        DETECTED_SCAN_STATUS="unknown"
    elif [ -n "$uri" ]; then
        DETECTED_MODEL="Unknown Ricoh/OEM USB Device (Candidate DDST)"
        DETECTED_PROTOCOL="unknown"
        DETECTED_FILTER="none"
        DETECTED_PPD="none"
        DETECTED_QUEUE="none"
        DETECTED_SUPPORT_STATUS="protocol_candidate"
        DETECTED_SCAN_STATUS="unknown"
    fi
}

generate_unsupported_report() {
    local os_detail="Unknown"
    if [ "$OS" = "Darwin" ] && command -v sw_vers >/dev/null 2>&1; then
        os_detail="$(sw_vers -productName 2>/dev/null || echo macOS) $(sw_vers -productVersion 2>/dev/null || true) ($(uname -m))"
    elif [ -f /etc/os-release ]; then
        os_detail="$(grep -E '^PRETTY_NAME=' /etc/os-release 2>/dev/null | cut -d= -f2- | tr -d '"' || echo Linux) ($(uname -m))"
    else
        os_detail="$OS $(uname -r) ($(uname -m))"
    fi

    local cups_ver="Unknown"
    if command -v cups-config >/dev/null 2>&1; then
        cups_ver="$(cups-config --version 2>/dev/null || echo Unknown)"
    fi

    local usb_devices=""
    local b=""
    for candidate in "/usr/libexec/cups/backend/usb" \
                     "/usr/lib/cups/backend/usb" \
                     "/usr/local/libexec/cups/backend/usb" \
                     "/usr/pkg/libexec/cups/backend/usb"; do
        if [ -x "$candidate" ]; then
            b="$candidate"
            break
        fi
    done
    if [ -n "$b" ]; then
        usb_devices="$("$b" 2>/dev/null || true)"
    fi
    if [ -z "$usb_devices" ] && command -v lpinfo >/dev/null 2>&1; then
        if command -v perl >/dev/null 2>&1; then
            usb_devices="$(perl -e 'alarm 2; exec @ARGV' lpinfo -v 2>/dev/null | grep -i "usb" || true)"
        elif command -v timeout >/dev/null 2>&1; then
            usb_devices="$(timeout 2 lpinfo -v 2>/dev/null | grep -i "usb" || true)"
        fi
    fi
    if [ -z "$usb_devices" ] && [ "$OS" = "Darwin" ] && command -v ioreg >/dev/null 2>&1; then
        usb_devices="$(ioreg -p IOUSB -l -w 0 2>/dev/null | grep -iE '"USB Product Name"|"USB Vendor Name"|"idVendor"|"idProduct"' | head -n 30 || true)"
    elif [ -z "$usb_devices" ] && command -v lsusb >/dev/null 2>&1; then
        usb_devices="$(lsusb 2>/dev/null || true)"
    fi
    if [ -n "$usb_devices" ]; then
        usb_devices="$(printf '%s\n' "$usb_devices" | redact_text)"
    else
        usb_devices="None detected (ensure printer is powered on and connected via USB)"
    fi

    local cups_log=""
    if [ -r /var/log/cups/error_log ]; then
        cups_log="$(tail -n 30 /var/log/cups/error_log 2>/dev/null | sed -E 's|/Users/[^/ ]+|/Users/<redacted>|g; s|/home/[^/ ]+|/home/<redacted>|g' || true)"
    else
        cups_log="(Not readable without sudo; run 'sudo tail -n 30 /var/log/cups/error_log' to attach)"
    fi

    local target_file="$REPORT_FILE"
    if ! touch "$target_file" 2>/dev/null; then
        target_file="/tmp/unsupported_printer_report.md"
    fi

    cat << EOF > "$target_file"
### Request Type
Hardware Compatibility Report / Support Request for Unsupported Printer

### Environment
- **OS & Architecture**: $os_detail
- **CUPS Version**: $cups_ver
- **Auto-Detected Status**: ${DETECTED_MODEL:-Not Detected / Unsupported}

### Connected USB Printers & IEEE 1284 Device IDs
\`\`\`text
$usb_devices
\`\`\`

### Recent CUPS Error Log (Last 30 lines)
\`\`\`text
$cups_log
\`\`\`
EOF

    local issue_url="https://github.com/ankitsingh99/ricoh-universal-ddst-driver/issues/new?template=feature_request.yml"
    if command -v python3 >/dev/null 2>&1; then
        issue_url="$(python3 - "$target_file" "$os_detail" << 'PYEOF'
import sys, urllib.parse
report_path, os_detail = sys.argv[1], sys.argv[2]
with open(report_path, "r", encoding="utf-8", errors="replace") as f:
    details = f.read()
if len(details) > 3500:
    details = details[:3500] + "\n... (truncated; see full unsupported_printer_report.md)"
params = {
    "template": "feature_request.yml",
    "title": "[Support Request]: Unsupported Printer on " + os_detail,
    "technical_details": details,
}
print("https://github.com/ankitsingh99/ricoh-universal-ddst-driver/issues/new?" + urllib.parse.urlencode(params))
PYEOF
)"
    fi

    echo "=================================================================="
    echo " Unsupported Printer Diagnostic & GitHub Issue Generator"
    echo "=================================================================="
    echo "  Saved full diagnostic report to:"
    echo "    $target_file"
    echo ""
    echo "  Open this pre-filled GitHub Issue link in your browser:"
    echo "    $issue_url"
    echo "=================================================================="

    if [ "$SUBMIT_ISSUE" -eq 1 ]; then
        if command -v gh >/dev/null 2>&1 && gh auth status >/dev/null 2>&1; then
            echo "[*] Submitting GitHub issue via 'gh' CLI..."
            gh issue create \
                --repo ankitsingh99/ricoh-universal-ddst-driver \
                --title "[Support Request]: Unsupported Printer on $os_detail" \
                --body-file "$target_file" \
                --label enhancement
        else
            echo "[!] 'gh' CLI is not installed or not authenticated."
            echo "    Open the URL above in your browser or run 'gh auth login' first."
            return 1
        fi
    fi
}

if [ "${BASH_SOURCE[0]}" = "${0}" ]; then
    query_cups_backend || query_macos_usb || query_linux_sysfs || query_lpinfo || true
    if [ -n "$DETECTED_URI" ]; then
        classify_model "$DETECTED_URI"
    fi

    # --------------------------------------------------------------------------
    # Output Presentation
    # --------------------------------------------------------------------------
    if [ "$MODE" = "report" ]; then
        generate_unsupported_report
    elif [ "$MODE" = "json" ]; then
        if [ -n "$DETECTED_MODEL" ]; then
            local safe_uri
            safe_uri="$(printf '%s' "$DETECTED_URI" | redact_text)"
            if command -v python3 >/dev/null 2>&1; then
                python3 - "$DETECTED_MODEL" "$DETECTED_PROTOCOL" "$DETECTED_FILTER" "$DETECTED_PPD" "$DETECTED_QUEUE" "$safe_uri" "$DETECTED_SOURCE" "$DETECTED_SCANNER" "$DETECTED_SUPPORT_STATUS" "$DETECTED_SCAN_STATUS" << 'PYEOF'
import json, sys
model, proto, flt, ppd, queue, uri, src, scanner, support_status, scan_status = sys.argv[1:11]
print(json.dumps({
    "status": "detected",
    "model": model,
    "protocol": proto,
    "filter": flt,
    "ppd": ppd,
    "queue": queue,
    "device_uri": uri,
    "discovery_source": src,
    "support_status": support_status,
    "scan_status": scan_status,
    "scanner": scanner,
    "scanner_supported": scan_status in ("verified", "implemented_unverified"),
}, indent=2))
PYEOF
            else
                echo '{"status":"detected","model":"'"${DETECTED_MODEL//\"/\\\"}"'","support_status":"'"$DETECTED_SUPPORT_STATUS"'"}'
            fi
        else
            cat << 'EOF'
{
  "status": "not_detected",
  "support_status": "unknown",
  "message": "No active supported USB or network printer currently detected. Run './detect_printer.sh --report' to generate a redacted diagnostic report."
}
EOF
        fi
    elif [ "$MODE" = "quiet" ]; then
        if [ -n "$DETECTED_MODEL" ]; then
            echo "$DETECTED_MODEL|$DETECTED_PROTOCOL|$DETECTED_PPD|$DETECTED_QUEUE|$DETECTED_URI|$DETECTED_SCANNER"
        else
            echo "NONE"
        fi
    else
        echo "=================================================================="
        echo " Ricoh Universal Driver: Auto Printer & Scanner Model Detection"
        echo " Operating System: $OS ($(uname -m))"
        echo "=================================================================="
        if [ -n "$DETECTED_MODEL" ]; then
            echo "  Status:           CONNECTED & DETECTED"
            echo "  Printer Model:    $DETECTED_MODEL"
            echo "  Protocol Family:  $DETECTED_PROTOCOL"
            echo "  CUPS Filter:      $DETECTED_FILTER"
            echo "  Recommended PPD:  $DETECTED_PPD"
            echo "  Queue Name:       $DETECTED_QUEUE"
            echo "  Device URI:       $DETECTED_URI"
            echo "  Discovery Source: $DETECTED_SOURCE"
            echo "  Support Status:   $DETECTED_SUPPORT_STATUS"
            echo "  Scanner Engine:   $DETECTED_SCANNER"
            echo "  Scanner Status:   $DETECTED_SCAN_STATUS"
            echo "=================================================================="
            echo "To register this printer queue automatically, run:"
            echo "  sudo ./setup.sh"
            if [ "$DETECTED_SCANNER" != "None" ]; then
                echo ""
                echo "Scanner Ready! To scan from terminal or launch scanning daemon:"
                echo "  ricoh-scan scan -o scan.ppm --res 300 --mode color"
            fi
        else
            echo "  Status:           NO SUPPORTED PRINTER DETECTED"
            echo ""
            echo "  No supported Ricoh / Lenovo / OEM printer is currently detected on USB."
            echo "  Plug in your printer via USB and power it on, or configure"
            echo "  a network socket queue manually (e.g. socket://<ip>:9100)."
            echo ""
            echo "  Supported Model Families:"
            echo "    • Ricoh SP 100 / 110 / 111 / 200 / 210 / 230 / 310 (DDST -> rastertoricohddst)"
            echo "    • Ricoh SP 150 / 150SU Series                      (LHPL -> rastertoricohlhpl)"
            echo "    • Ricoh SP 210SU MFP                               (GDI  -> rastertoricohgdi)"
            echo "    • Lenovo LJ2268 / LJ2208 / M7208 / M7268 / M100D   (LHPL -> rastertoricohlhpl)"
            echo "    • OEM Clones: Gestetner, Lanier, Savin, Nashuatec, Rex-Rotary, NRG, Infotec"
            echo ""
            echo "  Have an unsupported printer? Generate a pre-filled GitHub issue with logs:"
            echo "    ./detect_printer.sh --report"
            echo "=================================================================="
        fi
    fi
fi

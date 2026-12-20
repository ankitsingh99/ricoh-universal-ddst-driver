#include "ricohwire.h"

#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static const ricoh_error_info_t error_table[] = {
    { RICOH_ERR_OK, "OK", "core", 1, "Success", "None" },
    { RICOH_ERR_INVALID_ARG, "INVALID_ARG", "core", 0, "Invalid argument supplied", "Check CLI options and input parameters" },
    { RICOH_ERR_DEVICE_NOT_FOUND, "DEVICE_NOT_FOUND", "discovery", 1, "Device not found", "Ensure printer is powered on and connected directly to USB" },
    { RICOH_ERR_UNSUPPORTED_DEVICE, "UNSUPPORTED_DEVICE", "registry", 0, "Device is not supported or verified", "Run driverctl diagnose and submit a hardware report" },
    { RICOH_ERR_PROTOCOL_MISMATCH, "PROTOCOL_MISMATCH", "protocol", 0, "Printer protocol does not match selected filter", "Check model mapping in SUPPORTED_MODELS.md" },
    { RICOH_ERR_USB_PERMISSION, "USB_PERMISSION", "transport", 1, "USB permission denied", "Check udev rules (Linux) or Privacy & Security accessory prompt (macOS)" },
    { RICOH_ERR_USB_BUSY, "USB_BUSY", "transport", 1, "USB device is busy", "Wait for active print/scan jobs to complete or stop conflicting daemons" },
    { RICOH_ERR_USB_TIMEOUT, "USB_TIMEOUT", "transport", 1, "USB transfer timed out", "Avoid unpowered USB hubs and verify cable integrity" },
    { RICOH_ERR_SHORT_TRANSFER, "SHORT_TRANSFER", "transport", 1, "Incomplete read or write transfer", "Check USB connection and retry only if no page output occurred" },
    { RICOH_ERR_INVALID_RASTER, "INVALID_RASTER", "raster", 0, "Invalid or malformed CUPS raster input", "Check PPD settings, paper size, and CUPS filter chain" },
    { RICOH_ERR_COMPRESSION_FAILED, "COMPRESSION_FAILED", "compression", 0, "JBIG compression failed", "Check available memory and raster dimensions" },
    { RICOH_ERR_INVALID_PACKET, "INVALID_PACKET", "protocol", 0, "Invalid packet framing or checksum mismatch", "Inspect stream with driverctl capture" },
    { RICOH_ERR_OUT_OF_MEMORY, "OUT_OF_MEMORY", "memory", 1, "Out of memory", "Reduce concurrent jobs or resolution on low-RAM hosts" },
    { RICOH_ERR_CANCELLED, "CANCELLED", "job", 1, "Job cancelled by user or signal", "None" },
    { RICOH_ERR_DISCONNECTED, "DISCONNECTED", "transport", 1, "Device disconnected mid-job (outcome unknown)", "Check printer output before manually retrying to avoid duplicate pages" },
    { RICOH_ERR_SCAN_CALIBRATION, "SCAN_CALIBRATION", "scanner", 1, "Scanner calibration failed", "Run ricoh-scan reset and verify flatbed lid/sensor state" },
    { RICOH_ERR_SCAN_ACQUIRE, "SCAN_ACQUIRE", "scanner", 1, "Scanner image acquisition failed", "Run ricoh-scan reset and reconnect USB directly" },
    { RICOH_ERR_OUTPUT_IO, "OUTPUT_IO", "io", 0, "Output write or atomic commit failed", "Check destination path permissions and free disk space" },
    { RICOH_ERR_DISCOVERY_FAILED, "DISCOVERY_FAILED", "discovery", 1, "Device discovery failed", "Verify CUPS scheduler or OS USB subsystem is available" },
    { RICOH_ERR_SERVICE_UNAVAILABLE, "SERVICE_UNAVAILABLE", "service", 1, "Required system service is unavailable", "Start cupsd / avahi-daemon if required" },
    { RICOH_ERR_OVERFLOW, "OVERFLOW", "memory", 0, "Integer or buffer size overflow prevented", "Verify raster dimensions and input bounds" },
};

const ricoh_error_info_t *ricoh_error_info(ricoh_error_code_t code)
{
    size_t count = sizeof(error_table) / sizeof(error_table[0]);
    for (size_t i = 0; i < count; i++) {
        if (error_table[i].code == code) {
            return &error_table[i];
        }
    }
    return &error_table[1];
}

int ricoh_checked_mul_size(size_t a, size_t b, size_t *out)
{
    if (!out) return 0;
    if (a != 0 && b > SIZE_MAX / a) {
        *out = 0;
        return 0;
    }
    *out = a * b;
    return 1;
}

int ricoh_checked_add_size(size_t a, size_t b, size_t *out)
{
    if (!out) return 0;
    if (b > SIZE_MAX - a) {
        *out = 0;
        return 0;
    }
    *out = a + b;
    return 1;
}

/*
 * Strip CR, LF, ESC, and non-printable control characters so job metadata
 * cannot inject additional PJL directives.
 */
size_t ricoh_sanitize_pjl_value(const char *src, char *dst, size_t dst_size)
{
    size_t out = 0;
    if (!dst || dst_size == 0) return 0;
    if (!src) {
        dst[0] = '\0';
        return 0;
    }
    for (size_t i = 0; src[i] != '\0' && out + 1 < dst_size; i++) {
        unsigned char c = (unsigned char)src[i];
        if (c >= 0x20 && c <= 0x7e && c != '"' && c != '\\') {
            dst[out++] = (char)c;
        } else if (c == ' ' || c == '\t') {
            dst[out++] = ' ';
        }
    }
    dst[out] = '\0';
    return out;
}

/*
 * Redact `serial=<value>` URI parameters (case-insensitive) for safe reports.
 */
size_t ricoh_redact_serials(const char *src, char *dst, size_t dst_size)
{
    size_t i = 0;
    size_t o = 0;
    if (!dst || dst_size == 0) return 0;
    if (!src) {
        dst[0] = '\0';
        return 0;
    }

    while (src[i] != '\0' && o + 1 < dst_size) {
        if (strncasecmp(src + i, "serial=", 7) == 0) {
            const char *tag = "serial=<REDACTED>";
            size_t tlen = strlen(tag);
            for (size_t k = 0; k < tlen && o + 1 < dst_size; k++) {
                dst[o++] = tag[k];
            }
            i += 7;
            while (src[i] != '\0' && src[i] != '&' && !isspace((unsigned char)src[i])) {
                i++;
            }
        } else {
            dst[o++] = src[i++];
        }
    }
    dst[o] = '\0';
    return o;
}

uint8_t ricoh_lhpl_xor(const uint8_t *buf, size_t len)
{
    uint8_t xor_val = 0;
    if (!buf) return 0;
    for (size_t i = 0; i < len; i++) {
        xor_val ^= buf[i];
    }
    return xor_val;
}

void ricoh_lhpl_build_sj(uint8_t out[64], uint16_t copies)
{
    if (!out) return;
    memset(out, 0, 64);
    out[0] = 0x1b; out[1] = 'L'; out[2] = 'H'; out[3] = '@';
    out[4] = 's';  out[5] = 'j';
    out[6] = 0x01; out[7] = 0x00;
    out[8] = (uint8_t)(copies & 0xffu);
    out[9] = (uint8_t)((copies >> 8) & 0xffu);
    out[63] = ricoh_lhpl_xor(out, 63);
}

void ricoh_lhpl_build_ep(uint8_t out[64])
{
    if (!out) return;
    memset(out, 0, 64);
    out[0] = 0x1b; out[1] = 'L'; out[2] = 'H'; out[3] = '@';
    out[4] = 'e';  out[5] = 'p';
    out[63] = ricoh_lhpl_xor(out, 63);
}

const char *ricoh_proto_name(ricoh_proto_t proto)
{
    switch (proto) {
    case RICOH_PROTO_DDST: return "ddst";
    case RICOH_PROTO_GDI:  return "gdi";
    case RICOH_PROTO_LHPL: return "lhpl";
    default:               return "unknown";
    }
}

const char *ricoh_support_status_name(ricoh_support_status_t status)
{
    switch (status) {
    case RICOH_SUPPORT_VERIFIED:               return "verified";
    case RICOH_SUPPORT_IMPLEMENTED_UNVERIFIED: return "implemented_unverified";
    case RICOH_SUPPORT_PROTOCOL_CANDIDATE:     return "protocol_candidate";
    case RICOH_SUPPORT_EXPERIMENTAL:           return "experimental";
    case RICOH_SUPPORT_UNSUPPORTED:            return "unsupported";
    default:                                   return "unknown";
    }
}

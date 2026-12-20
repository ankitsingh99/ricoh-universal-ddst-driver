#ifndef RICOHWIRE_H
#define RICOHWIRE_H

#include "ricoh_error.h"
#include <stddef.h>
#include <stdint.h>

typedef enum {
    RICOH_PROTO_UNKNOWN = 0,
    RICOH_PROTO_DDST,
    RICOH_PROTO_GDI,
    RICOH_PROTO_LHPL
} ricoh_proto_t;

typedef enum {
    RICOH_SUPPORT_UNKNOWN = 0,
    RICOH_SUPPORT_VERIFIED,
    RICOH_SUPPORT_IMPLEMENTED_UNVERIFIED,
    RICOH_SUPPORT_PROTOCOL_CANDIDATE,
    RICOH_SUPPORT_EXPERIMENTAL,
    RICOH_SUPPORT_UNSUPPORTED
} ricoh_support_status_t;

enum {
    RICOH_FLAG_NONE            = 0,
    RICOH_FLAG_VERIFIED_HW     = (1u << 0),
    RICOH_FLAG_DUPLEX_MANUAL   = (1u << 1),
    RICOH_FLAG_DUPLEX_AUTO_EXP = (1u << 2),
    RICOH_FLAG_HAS_RTSCAN      = (1u << 3),
    RICOH_FLAG_SCAN_VERIFIED   = (1u << 4)
};

typedef struct {
    uint16_t vendor_id;       /* 0 if unknown / not hardcoded */
    uint16_t product_id;      /* 0 if unknown / not hardcoded */
    const char *model_id;
    const char *match_token;  /* Case-insensitive substring for IEEE-1284 / URI */
    ricoh_proto_t protocol;
    const char *filter_name;
    const char *ppd_path;
    uint16_t max_dpi_x;
    uint16_t max_dpi_y;
    uint32_t band_height;     /* e.g. 256 for GDI, 128 for LHPL */
    uint32_t top_pad_lines;   /* e.g. 128 for LHPL stall prevention */
    uint32_t align_bytes;     /* e.g. 32 for GDI */
    ricoh_support_status_t print_status;
    ricoh_support_status_t scan_status;
    uint32_t flags;
} ricoh_device_quirk_t;

typedef struct {
    const ricoh_device_quirk_t *quirk; /* NULL if unknown */
    const char *confidence;            /* "high", "medium", "low", "none" */
    const char *reason;
    int safe_to_auto_install;
    int requires_confirmation;
} ricoh_match_result_t;

/* Safe arithmetic helpers */
int ricoh_checked_mul_size(size_t a, size_t b, size_t *out);
int ricoh_checked_add_size(size_t a, size_t b, size_t *out);

/* String sanitization & redaction */
size_t ricoh_sanitize_pjl_value(const char *src, char *dst, size_t dst_size);
size_t ricoh_redact_serials(const char *src, char *dst, size_t dst_size);

/* Protocol framing helpers */
uint8_t ricoh_lhpl_xor(const uint8_t *buf, size_t len);
void ricoh_lhpl_build_sj(uint8_t out[64], uint16_t copies);
void ricoh_lhpl_build_ep(uint8_t out[64]);

/* Registry / quirks lookup */
const ricoh_device_quirk_t *ricoh_quirks_table(size_t *count_out);
ricoh_match_result_t ricoh_match_device(uint16_t vid, uint16_t pid, const char *identity_str);

/* Display helpers */
const char *ricoh_proto_name(ricoh_proto_t proto);
const char *ricoh_support_status_name(ricoh_support_status_t status);

#endif /* RICOHWIRE_H */

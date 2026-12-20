#ifndef RICOH_SCANNER_CORE_H
#define RICOH_SCANNER_CORE_H

#include "ricoh_scanner.h"
#include <stddef.h>
#include <stdint.h>

/*
 * Transport-independent shared scanner core API (Section 6.2).
 * Single entry surface for CLI, SANE backend, and future eSCL server.
 */
typedef struct scanner_device scanner_device_t;

typedef struct {
    uint16_t vendor_id;
    uint16_t product_id;
    char model_name[64];
    int verified; /* 0 = E1_PROTOCOL_INFERRED, 1 = E3/E4 */
} scanner_identity_t;

typedef struct {
    scanner_identity_t items[8];
    size_t count;
} scanner_device_list_t;

typedef struct {
    unsigned dpi_list[2];
    size_t dpi_count;
    int supports_gray;
    int supports_color;
    uint32_t max_width_px_300;
    uint32_t max_height_px_300;
} scanner_capabilities_t;

typedef struct {
    unsigned dpi;
    unsigned width;
    unsigned height;
    unsigned channels;
    unsigned bits_per_channel;
    unsigned bytes_per_line;
} scanner_parameters_t;

int scanner_discover(scanner_device_list_t *out);
int scanner_open(const scanner_identity_t *id, RicohScanner *backend, scanner_device_t **out);
int scanner_get_capabilities(scanner_device_t *dev, scanner_capabilities_t *out);
int scanner_set_parameters(scanner_device_t *dev, const scanner_parameters_t *params);
int scanner_start(scanner_device_t *dev);
int scanner_read(scanner_device_t *dev, uint8_t *buffer, size_t capacity, size_t *bytes_read);
int scanner_cancel(scanner_device_t *dev);
void scanner_close(scanner_device_t *dev);

#endif /* RICOH_SCANNER_CORE_H */

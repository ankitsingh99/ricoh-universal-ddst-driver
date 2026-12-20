#ifndef RICOH_ERROR_H
#define RICOH_ERROR_H

/*
 * Standardized machine-readable error taxonomy for libricohwire,
 * filters, scanner adapters, and diagnostic tooling.
 *
 * SPDX-License-Identifier: MIT
 */

typedef enum {
    RICOH_ERR_OK = 0,
    RICOH_ERR_INVALID_ARG,
    RICOH_ERR_DEVICE_NOT_FOUND,
    RICOH_ERR_UNSUPPORTED_DEVICE,
    RICOH_ERR_PROTOCOL_MISMATCH,
    RICOH_ERR_USB_PERMISSION,
    RICOH_ERR_USB_BUSY,
    RICOH_ERR_USB_TIMEOUT,
    RICOH_ERR_SHORT_TRANSFER,
    RICOH_ERR_INVALID_RASTER,
    RICOH_ERR_COMPRESSION_FAILED,
    RICOH_ERR_INVALID_PACKET,
    RICOH_ERR_OUT_OF_MEMORY,
    RICOH_ERR_CANCELLED,
    RICOH_ERR_DISCONNECTED,
    RICOH_ERR_SCAN_CALIBRATION,
    RICOH_ERR_SCAN_ACQUIRE,
    RICOH_ERR_OUTPUT_IO,
    RICOH_ERR_DISCOVERY_FAILED,
    RICOH_ERR_SERVICE_UNAVAILABLE,
    RICOH_ERR_OVERFLOW
} ricoh_error_code_t;

typedef struct {
    ricoh_error_code_t code;
    const char *id;
    const char *subsystem;
    int recoverable;
    const char *message;
    const char *suggested_action;
} ricoh_error_info_t;

const ricoh_error_info_t *ricoh_error_info(ricoh_error_code_t code);

#endif /* RICOH_ERROR_H */

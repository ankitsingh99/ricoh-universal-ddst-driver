#ifndef RICOH_SCANNER_H
#define RICOH_SCANNER_H

#include <stddef.h>
#include <stdint.h>

#include "ricoh_protocol.h"

typedef enum {
    RICOH_RESULT_OK = 0,
    RICOH_RESULT_INVALID_ARGUMENT,
    RICOH_RESULT_INVALID_DPI,
    RICOH_RESULT_INVALID_MODE,
    RICOH_RESULT_INVALID_LAYOUT,
    RICOH_RESULT_BUSY,
    RICOH_RESULT_NO_DEVICE,
    RICOH_RESULT_ACCESS_DENIED,
    RICOH_RESULT_DEVICE_GONE,
    RICOH_RESULT_SHORT_TRANSFER,
    RICOH_RESULT_OVERFLOW,
    RICOH_RESULT_TIMEOUT,
    RICOH_RESULT_CANCELLED,
    RICOH_RESULT_PROTOCOL,
    RICOH_RESULT_TEMP_IO,
    RICOH_RESULT_OUTPUT_IO,
    RICOH_RESULT_DISK_FULL,
    RICOH_RESULT_RECOVERY_FAILED,
    RICOH_RESULT_NO_MEMORY,
    RICOH_RESULT_INTERNAL
} RicohResultCode;

typedef enum {
    RICOH_SCAN_STATE_IDLE = 0,
    RICOH_SCAN_STATE_VALIDATING,
    RICOH_SCAN_STATE_LOCKING,
    RICOH_SCAN_STATE_OPENING,
    RICOH_SCAN_STATE_CHECKING,
    RICOH_SCAN_STATE_RECOVERING,
    RICOH_SCAN_STATE_PREPARING_OUTPUT,
    RICOH_SCAN_STATE_CONFIGURING,
    RICOH_SCAN_STATE_STARTING,
    RICOH_SCAN_STATE_SCANNING,
    RICOH_SCAN_STATE_STOPPING,
    RICOH_SCAN_STATE_DRAINING,
    RICOH_SCAN_STATE_FINALIZING,
    RICOH_SCAN_STATE_COMPLETE,
    RICOH_SCAN_STATE_CANCELLED,
    RICOH_SCAN_STATE_FAILED
} RicohScanState;

typedef struct {
    int dpi;
    RicohScanMode mode;
    uint32_t width;
    uint32_t height;
    size_t raw_stride;
    uint8_t channels;
    size_t raw_bytes;
    size_t output_bytes;
} RicohScanLayout;

typedef struct {
    int present;
    uint32_t max_width_mils;
    uint32_t max_height_mils;
    uint32_t x_resolution;
    uint32_t y_resolution;
    uint32_t mode;
    uint32_t image_size;
    uint32_t bytes_per_line;
    uint32_t x_resolution_repeat;
    uint32_t y_resolution_repeat;
} RicohScanCapabilities;

typedef struct {
    int dpi;
    RicohScanMode mode;
} RicohScanRequest;

typedef struct {
    RicohResultCode code;
    size_t bytes;
    int system_code;
} RicohTransfer;

typedef struct {
    void *context;
    RicohResultCode (*open)(void *context);
    void (*close)(void *context);
    RicohTransfer (*write)(void *context, const uint8_t *data,
                           size_t length, unsigned timeout_ms);
    RicohTransfer (*read)(void *context, uint8_t *data, size_t length,
                          unsigned timeout_ms);
    RicohResultCode (*clear_halts)(void *context);
    RicohResultCode (*reset)(void *context);
    void (*sleep_ms)(void *context, unsigned milliseconds);
} RicohTransportOps;

typedef struct {
    void *context;
    RicohResultCode (*begin)(void *context,
                             const RicohScanLayout *layout);
    RicohResultCode (*write_raw)(void *context, const uint8_t *data,
                                 size_t length);
    RicohResultCode (*read_raw_at)(void *context, size_t offset,
                                   uint8_t *data, size_t length);
    RicohResultCode (*write_output)(void *context, const uint8_t *data,
                                    size_t length);
    RicohResultCode (*commit)(void *context);
    void (*abort)(void *context);
} RicohScanSinkOps;

typedef struct {
    void *context;
    RicohResultCode (*acquire)(void *context, unsigned timeout_ms);
    void (*release)(void *context);
} RicohLockOps;

typedef struct {
    RicohScanState state;
    size_t completed;
    size_t total;
    uint32_t rows_completed;
    uint32_t rows_total;
} RicohScanProgress;

typedef struct {
    void *context;
    int (*should_cancel)(void *context);
    void (*progress)(void *context, const RicohScanProgress *progress);
} RicohScanCallbacks;

typedef struct {
    RicohTransportOps transport;
    RicohScanSinkOps sink;
    RicohLockOps lock;
    RicohScanCallbacks callbacks;
    unsigned lock_timeout_ms;
    unsigned max_idle_reads;
} RicohScanner;

typedef struct {
    RicohResultCode code;
    RicohScanState state;
    RicohScanLayout layout;
    size_t received_bytes;
    int system_code;
    int recovery_attempted;
    int recovery_succeeded;
    RicohScanCapabilities capabilities;
} RicohScanResult;

RicohResultCode ricoh_scan_layout(int dpi, RicohScanMode mode,
                                  RicohScanLayout *layout);
RicohScanResult ricoh_scanner_probe(RicohScanner *scanner);
RicohScanResult ricoh_scanner_recover(RicohScanner *scanner);
RicohScanResult ricoh_scanner_scan(RicohScanner *scanner,
                                   const RicohScanRequest *request);
const char *ricoh_result_string(RicohResultCode code);
const char *ricoh_scan_state_string(RicohScanState state);
int ricoh_parse_get_parameter(const uint8_t *data, size_t length,
                              RicohScanCapabilities *capabilities);
int ricoh_format_status_text(const RicohScanResult *result, char *buffer,
                             size_t size);
int ricoh_format_status_json(const RicohScanResult *result, char *buffer,
                             size_t size);

#endif

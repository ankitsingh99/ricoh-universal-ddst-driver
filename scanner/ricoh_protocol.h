#ifndef RICOH_PROTOCOL_H
#define RICOH_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

#define RICOH_PARAMETER_SIZE     32
#define RICOH_GET_PARAMETER_SIZE 36
#define RICOH_LUT_COMMAND_SIZE 6
#define RICOH_LUT_SIZE         3072

#define RICOH_OP_GET_STATUS    0x01
#define RICOH_OP_GET_PARAMETER 0x02
#define RICOH_OP_SET_PARAMETER 0x03
#define RICOH_OP_START_SCAN    0x04
#define RICOH_OP_STOP_SCAN     0x05
#define RICOH_OP_SET_LUT       0x09

typedef enum {
    RICOH_SCAN_GRAY = 1,
    RICOH_SCAN_COLOR = 2,
} RicohScanMode;

typedef struct {
    void *context;
    int (*write)(void *context, const uint8_t *data, size_t length);
    int (*read)(void *context, uint8_t *data, size_t length, int timeout_ms);
} RicohTransport;

int ricoh_send_scan_setup(
    const RicohTransport *transport,
    int dpi,
    RicohScanMode mode
);
int ricoh_send_start(const RicohTransport *transport);
int ricoh_send_stop(const RicohTransport *transport);
size_t ricoh_next_read_size(
    size_t expected,
    size_t received,
    size_t transfer_capacity
);
size_t ricoh_drain_input(
    const RicohTransport *transport,
    uint8_t *buffer,
    size_t capacity,
    size_t max_reads,
    int timeout_ms
);

#endif

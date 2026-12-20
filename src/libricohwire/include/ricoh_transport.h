#ifndef RICOH_TRANSPORT_H
#define RICOH_TRANSPORT_H

#include "ricoh_error.h"
#include <stddef.h>
#include <stdint.h>

typedef struct {
    ricoh_error_code_t code;
    size_t bytes;
} ricoh_io_result_t;

typedef struct {
    void *ctx;
    ricoh_io_result_t (*write_ep)(void *ctx, uint8_t ep, const uint8_t *data, size_t len, unsigned timeout_ms);
    ricoh_io_result_t (*read_ep)(void *ctx, uint8_t ep, uint8_t *buf, size_t cap, unsigned timeout_ms);
    void (*close)(void *ctx);
} ricoh_usb_transport_t;

/* Scripted mock USB transport for deterministic CI testing (Section 15). */
#define RICOH_MOCK_MAX_STEPS 64

typedef struct {
    int is_write;
    uint8_t ep;
    ricoh_error_code_t inject_err;
    size_t partial_limit;       /* 0 = transfer full length */
    const uint8_t *reply_data;  /* for read steps */
    size_t reply_len;
} ricoh_mock_step_t;

typedef struct {
    ricoh_mock_step_t steps[RICOH_MOCK_MAX_STEPS];
    size_t step_count;
    size_t step_index;
    uint8_t expected_out_ep;
    uint8_t expected_in_ep;
    size_t total_written;
    size_t total_read;
    int closed;
} ricoh_mock_usb_t;

void ricoh_mock_usb_init(ricoh_mock_usb_t *m, uint8_t out_ep, uint8_t in_ep);
int ricoh_mock_usb_add_write(ricoh_mock_usb_t *m, uint8_t ep, size_t partial_limit, ricoh_error_code_t err);
int ricoh_mock_usb_add_read(ricoh_mock_usb_t *m, uint8_t ep, const uint8_t *data, size_t len, ricoh_error_code_t err);
ricoh_usb_transport_t ricoh_mock_usb_transport(ricoh_mock_usb_t *m);

#endif /* RICOH_TRANSPORT_H */

#include "ricoh_transport.h"

#include <string.h>

void ricoh_mock_usb_init(ricoh_mock_usb_t *m, uint8_t out_ep, uint8_t in_ep)
{
    if (!m) return;
    memset(m, 0, sizeof(*m));
    m->expected_out_ep = out_ep;
    m->expected_in_ep = in_ep;
}

int ricoh_mock_usb_add_write(ricoh_mock_usb_t *m, uint8_t ep, size_t partial_limit, ricoh_error_code_t err)
{
    if (!m || m->step_count >= RICOH_MOCK_MAX_STEPS)
        return 0;
    ricoh_mock_step_t *s = &m->steps[m->step_count++];
    memset(s, 0, sizeof(*s));
    s->is_write = 1;
    s->ep = ep;
    s->partial_limit = partial_limit;
    s->inject_err = err;
    return 1;
}

int ricoh_mock_usb_add_read(ricoh_mock_usb_t *m, uint8_t ep, const uint8_t *data, size_t len, ricoh_error_code_t err)
{
    if (!m || m->step_count >= RICOH_MOCK_MAX_STEPS)
        return 0;
    ricoh_mock_step_t *s = &m->steps[m->step_count++];
    memset(s, 0, sizeof(*s));
    s->is_write = 0;
    s->ep = ep;
    s->reply_data = data;
    s->reply_len = len;
    s->inject_err = err;
    return 1;
}

static ricoh_io_result_t mock_write(void *ctx, uint8_t ep, const uint8_t *data, size_t len, unsigned timeout_ms)
{
    ricoh_mock_usb_t *m = (ricoh_mock_usb_t *)ctx;
    ricoh_io_result_t r = { RICOH_ERR_INVALID_ARG, 0 };
    (void)data; (void)timeout_ms;

    if (!m || m->closed) { r.code = RICOH_ERR_DISCONNECTED; return r; }
    if (m->expected_out_ep && ep != m->expected_out_ep) { r.code = RICOH_ERR_INVALID_ARG; return r; }
    if (m->step_index >= m->step_count) { r.code = RICOH_ERR_DISCONNECTED; return r; }

    ricoh_mock_step_t *s = &m->steps[m->step_index++];
    if (!s->is_write || (s->ep && s->ep != ep)) { r.code = RICOH_ERR_PROTOCOL_MISMATCH; return r; }

    size_t sent = (s->partial_limit > 0 && s->partial_limit < len) ? s->partial_limit : len;
    if (s->inject_err != RICOH_ERR_OK) {
        r.code = s->inject_err;
        r.bytes = (s->partial_limit > 0) ? sent : 0;
        m->total_written += r.bytes;
        return r;
    }
    m->total_written += sent;
    r.code = (sent < len) ? RICOH_ERR_SHORT_TRANSFER : RICOH_ERR_OK;
    r.bytes = sent;
    return r;
}

static ricoh_io_result_t mock_read(void *ctx, uint8_t ep, uint8_t *buf, size_t cap, unsigned timeout_ms)
{
    ricoh_mock_usb_t *m = (ricoh_mock_usb_t *)ctx;
    ricoh_io_result_t r = { RICOH_ERR_INVALID_ARG, 0 };
    (void)timeout_ms;

    if (!m || m->closed) { r.code = RICOH_ERR_DISCONNECTED; return r; }
    if (m->expected_in_ep && ep != m->expected_in_ep) { r.code = RICOH_ERR_INVALID_ARG; return r; }
    if (m->step_index >= m->step_count) { r.code = RICOH_ERR_USB_TIMEOUT; return r; }

    ricoh_mock_step_t *s = &m->steps[m->step_index++];
    if (s->is_write || (s->ep && s->ep != ep)) { r.code = RICOH_ERR_PROTOCOL_MISMATCH; return r; }
    if (s->inject_err != RICOH_ERR_OK) {
        r.code = s->inject_err;
        return r;
    }
    size_t n = s->reply_len < cap ? s->reply_len : cap;
    if (n > 0 && buf && s->reply_data) {
        memcpy(buf, s->reply_data, n);
    }
    m->total_read += n;
    r.code = (s->reply_len > cap) ? RICOH_ERR_OVERFLOW : RICOH_ERR_OK;
    r.bytes = n;
    return r;
}

static void mock_close(void *ctx)
{
    ricoh_mock_usb_t *m = (ricoh_mock_usb_t *)ctx;
    if (m) m->closed = 1;
}

ricoh_usb_transport_t ricoh_mock_usb_transport(ricoh_mock_usb_t *m)
{
    ricoh_usb_transport_t t = { m, mock_write, mock_read, mock_close };
    return t;
}

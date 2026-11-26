#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ricoh_scanner.h"

typedef struct {
    RicohScanLayout layout;
    RicohResultCode open_result;
    RicohResultCode clear_result;
    RicohResultCode reset_result;
    RicohResultCode fail_write_result;
    size_t fail_write_at;
    size_t write_count;
    size_t scan_offset;
    unsigned status_timeouts;
    int opened;
    int closed;
    int started;
    int stopped;
    int pending_status;
    int pending_parameter;
    int detached_during_scan;
    int overflow_during_scan;
    int overflow_extra_bytes;
    int always_timeout_scan;
    int always_empty_scan;
    unsigned empty_status_replies;
    RicohResultCode fail_scan_read;
    unsigned clear_failures;
    int clear_count;
    int reset_count;
} FakeTransport;

typedef struct {
    RicohScanLayout layout;
    RicohResultCode begin_result;
    RicohResultCode raw_write_result;
    RicohResultCode raw_read_result;
    RicohResultCode output_write_result;
    RicohResultCode commit_result;
    size_t raw_bytes;
    size_t output_bytes;
    size_t output_rows;
    const char *expected_header;
    int begun;
    int committed;
    int aborted;
} FakeSink;

typedef struct {
    RicohResultCode acquire_result;
    int acquired;
    int released;
    unsigned timeout_ms;
} FakeLock;

typedef struct {
    RicohScanProgress latest;
    RicohScanState states[64];
    size_t state_count;
    RicohScanState cancel_state;
    size_t cancel_at;
} CallbackCapture;

typedef struct {
    FakeTransport transport;
    FakeSink sink;
    FakeLock lock;
    CallbackCapture callbacks;
    RicohScanner scanner;
} Fixture;

static uint32_t opcode(const uint8_t *data, size_t length)
{
    if (length != 4)
        return UINT32_MAX;
    return (uint32_t)data[0] | ((uint32_t)data[1] << 8) |
           ((uint32_t)data[2] << 16) | ((uint32_t)data[3] << 24);
}

static uint8_t raw_value(const RicohScanLayout *layout, size_t offset)
{
    size_t row = offset / layout->raw_stride;
    size_t in_row = offset % layout->raw_stride;
    size_t pixel_bytes = (size_t)layout->width * layout->channels;

    if (in_row >= pixel_bytes)
        return 0xee;
    return (uint8_t)((row * 7 + in_row) % 251);
}

static RicohResultCode fake_open(void *context)
{
    FakeTransport *transport = context;
    transport->opened++;
    return transport->open_result;
}

static void fake_close(void *context)
{
    FakeTransport *transport = context;
    transport->closed++;
}

static RicohTransfer fake_write(void *context, const uint8_t *data,
                                size_t length, unsigned timeout_ms)
{
    FakeTransport *transport = context;
    uint32_t op = opcode(data, length);
    RicohTransfer result = { RICOH_RESULT_OK, length, 0 };

    (void)timeout_ms;
    transport->write_count++;
    if (transport->fail_write_at == transport->write_count) {
        result.code = transport->fail_write_result;
        result.bytes = 0;
        return result;
    }
    if (op == RICOH_OP_GET_STATUS)
        transport->pending_status = 1;
    else if (op == RICOH_OP_GET_PARAMETER)
        transport->pending_parameter = 1;
    else if (op == RICOH_OP_START_SCAN)
        transport->started++;
    else if (op == RICOH_OP_STOP_SCAN)
        transport->stopped++;
    return result;
}

static RicohTransfer fake_read(void *context, uint8_t *data, size_t length,
                               unsigned timeout_ms)
{
    FakeTransport *transport = context;
    RicohTransfer result = { RICOH_RESULT_OK, 0, 0 };

    (void)timeout_ms;
    if (transport->pending_status) {
        transport->pending_status = 0;
        if (transport->status_timeouts) {
            transport->status_timeouts--;
            result.code = RICOH_RESULT_TIMEOUT;
            return result;
        }
        if (transport->empty_status_replies) {
            transport->empty_status_replies--;
            return result;
        }
        if (length) {
            data[0] = 0;
            result.bytes = 1;
        }
        return result;
    }
    if (transport->pending_parameter) {
        static const uint32_t fields[] = {
            8500, 11700, 300, 300, 1, 8946016, 2552, 300, 300
        };

        transport->pending_parameter = 0;
        if (length < RICOH_GET_PARAMETER_SIZE) {
            result.code = RICOH_RESULT_SHORT_TRANSFER;
            return result;
        }
        for (size_t i = 0; i < 9; i++) {
            data[i * 4] = (uint8_t)fields[i];
            data[i * 4 + 1] = (uint8_t)(fields[i] >> 8);
            data[i * 4 + 2] = (uint8_t)(fields[i] >> 16);
            data[i * 4 + 3] = (uint8_t)(fields[i] >> 24);
        }
        result.bytes = RICOH_GET_PARAMETER_SIZE;
        return result;
    }
    if (!transport->started)
        return result;
    if (transport->fail_scan_read != RICOH_RESULT_OK) {
        result.code = transport->fail_scan_read;
        return result;
    }
    if (transport->detached_during_scan) {
        result.code = RICOH_RESULT_DEVICE_GONE;
        return result;
    }
    if (transport->overflow_during_scan) {
        result.code = RICOH_RESULT_OVERFLOW;
        return result;
    }
    if (transport->overflow_extra_bytes) {
        result.bytes = length + 1;
        return result;
    }
    if (transport->always_timeout_scan) {
        result.code = RICOH_RESULT_TIMEOUT;
        return result;
    }
    if (transport->always_empty_scan)
        return result;
    {
        size_t expected = transport->layout.raw_bytes;
        size_t available = expected - transport->scan_offset;
        size_t count = length < available ? length : available;

        for (size_t i = 0; i < count; i++)
            data[i] = raw_value(&transport->layout,
                                transport->scan_offset + i);
        transport->scan_offset += count;
        result.bytes = count;
    }
    return result;
}

static RicohResultCode fake_clear_halts(void *context)
{
    FakeTransport *transport = context;

    transport->clear_count++;
    if (transport->clear_failures) {
        transport->clear_failures--;
        return transport->clear_result;
    }
    return RICOH_RESULT_OK;
}

static RicohResultCode fake_reset(void *context)
{
    FakeTransport *transport = context;
    transport->reset_count++;
    return transport->reset_result;
}

static void fake_sleep(void *context, unsigned milliseconds)
{
    (void)context;
    (void)milliseconds;
}

static RicohResultCode fake_sink_begin(void *context,
                                       const RicohScanLayout *layout)
{
    FakeSink *sink = context;
    sink->begun++;
    sink->layout = *layout;
    return sink->begin_result;
}

static RicohResultCode fake_sink_write_raw(void *context,
                                           const uint8_t *data,
                                           size_t length)
{
    FakeSink *sink = context;

    if (sink->raw_write_result != RICOH_RESULT_OK)
        return sink->raw_write_result;
    for (size_t i = 0; i < length; i++)
        assert(data[i] == raw_value(&sink->layout, sink->raw_bytes + i));
    sink->raw_bytes += length;
    return RICOH_RESULT_OK;
}

static RicohResultCode fake_sink_read_raw_at(void *context, size_t offset,
                                             uint8_t *data, size_t length)
{
    FakeSink *sink = context;

    if (sink->raw_read_result != RICOH_RESULT_OK)
        return sink->raw_read_result;
    assert(offset <= sink->layout.raw_bytes);
    assert(length <= sink->layout.raw_bytes - offset);
    for (size_t i = 0; i < length; i++)
        data[i] = raw_value(&sink->layout, offset + i);
    return RICOH_RESULT_OK;
}

static RicohResultCode fake_sink_write_output(void *context,
                                              const uint8_t *data,
                                              size_t length)
{
    FakeSink *sink = context;
    size_t row_bytes = (size_t)sink->layout.width * sink->layout.channels;

    if (sink->output_write_result != RICOH_RESULT_OK)
        return sink->output_write_result;
    if (sink->output_bytes == 0) {
        size_t header_length = strlen(sink->expected_header);
        assert(length == header_length);
        assert(memcmp(data, sink->expected_header, length) == 0);
    } else {
        size_t destination_row = sink->output_rows;
        size_t source_row = sink->layout.height - 1 - destination_row;

        assert(length == row_bytes);
        for (size_t pixel = 0; pixel < sink->layout.width; pixel++) {
            size_t source_pixel = sink->layout.width - 1 - pixel;
            for (size_t channel = 0; channel < sink->layout.channels;
                 channel++) {
                size_t source_offset =
                    source_row * sink->layout.raw_stride +
                    source_pixel * sink->layout.channels + channel;
                assert(data[pixel * sink->layout.channels + channel] ==
                       raw_value(&sink->layout, source_offset));
            }
        }
        sink->output_rows++;
    }
    sink->output_bytes += length;
    return RICOH_RESULT_OK;
}

static RicohResultCode fake_sink_commit(void *context)
{
    FakeSink *sink = context;
    sink->committed++;
    return sink->commit_result;
}

static void fake_sink_abort(void *context)
{
    FakeSink *sink = context;
    sink->aborted++;
}

static RicohResultCode fake_lock_acquire(void *context, unsigned timeout_ms)
{
    FakeLock *lock = context;
    lock->acquired++;
    lock->timeout_ms = timeout_ms;
    return lock->acquire_result;
}

static void fake_lock_release(void *context)
{
    FakeLock *lock = context;
    lock->released++;
}

static void capture_progress(void *context,
                             const RicohScanProgress *progress)
{
    CallbackCapture *capture = context;

    capture->latest = *progress;
    if (capture->state_count == 0 ||
        capture->states[capture->state_count - 1] != progress->state) {
        assert(capture->state_count <
               sizeof(capture->states) / sizeof(capture->states[0]));
        capture->states[capture->state_count++] = progress->state;
    }
}

static int capture_cancel(void *context)
{
    CallbackCapture *capture = context;

    return capture->cancel_state != RICOH_SCAN_STATE_IDLE &&
           capture->latest.state == capture->cancel_state &&
           capture->latest.completed >= capture->cancel_at;
}

static void fixture_init(Fixture *fixture, int dpi, RicohScanMode mode,
                         const char *expected_header)
{
    RicohTransportOps transport_ops;
    RicohScanSinkOps sink_ops;
    RicohLockOps lock_ops;
    RicohScanCallbacks callbacks;

    memset(fixture, 0, sizeof(*fixture));
    assert(ricoh_scan_layout(dpi, mode, &fixture->transport.layout) ==
           RICOH_RESULT_OK);
    fixture->sink.expected_header = expected_header;

    memset(&transport_ops, 0, sizeof(transport_ops));
    transport_ops.context = &fixture->transport;
    transport_ops.open = fake_open;
    transport_ops.close = fake_close;
    transport_ops.write = fake_write;
    transport_ops.read = fake_read;
    transport_ops.clear_halts = fake_clear_halts;
    transport_ops.reset = fake_reset;
    transport_ops.sleep_ms = fake_sleep;

    memset(&sink_ops, 0, sizeof(sink_ops));
    sink_ops.context = &fixture->sink;
    sink_ops.begin = fake_sink_begin;
    sink_ops.write_raw = fake_sink_write_raw;
    sink_ops.read_raw_at = fake_sink_read_raw_at;
    sink_ops.write_output = fake_sink_write_output;
    sink_ops.commit = fake_sink_commit;
    sink_ops.abort = fake_sink_abort;

    memset(&lock_ops, 0, sizeof(lock_ops));
    lock_ops.context = &fixture->lock;
    lock_ops.acquire = fake_lock_acquire;
    lock_ops.release = fake_lock_release;

    memset(&callbacks, 0, sizeof(callbacks));
    callbacks.context = &fixture->callbacks;
    callbacks.progress = capture_progress;
    callbacks.should_cancel = capture_cancel;

    fixture->scanner.transport = transport_ops;
    fixture->scanner.sink = sink_ops;
    fixture->scanner.lock = lock_ops;
    fixture->scanner.callbacks = callbacks;
    fixture->scanner.lock_timeout_ms = 1250;
    fixture->scanner.max_idle_reads = 3;
}

static int saw_state(const CallbackCapture *capture, RicohScanState state)
{
    for (size_t i = 0; i < capture->state_count; i++)
        if (capture->states[i] == state)
            return 1;
    return 0;
}

static void assert_success_states(const CallbackCapture *capture)
{
    static const RicohScanState expected[] = {
        RICOH_SCAN_STATE_VALIDATING,
        RICOH_SCAN_STATE_LOCKING,
        RICOH_SCAN_STATE_OPENING,
        RICOH_SCAN_STATE_CHECKING,
        RICOH_SCAN_STATE_PREPARING_OUTPUT,
        RICOH_SCAN_STATE_CONFIGURING,
        RICOH_SCAN_STATE_STARTING,
        RICOH_SCAN_STATE_SCANNING,
        RICOH_SCAN_STATE_STOPPING,
        RICOH_SCAN_STATE_DRAINING,
        RICOH_SCAN_STATE_FINALIZING,
        RICOH_SCAN_STATE_COMPLETE,
    };

    assert(capture->state_count == sizeof(expected) / sizeof(expected[0]));
    for (size_t i = 0; i < capture->state_count; i++)
        assert(capture->states[i] == expected[i]);
}

static void assert_released(const Fixture *fixture)
{
    assert(fixture->lock.released == 1);
    assert(fixture->transport.closed == 1);
}

static void test_exact_hardware_layouts_and_orientation(void)
{
    static const struct {
        int dpi;
        RicohScanMode mode;
        uint32_t width;
        uint32_t height;
        size_t stride;
        uint8_t channels;
        const char *header;
    } cases[] = {
        { 300, RICOH_SCAN_GRAY, 2550, 3508, 2552, 1,
          "P5\n2550 3508\n255\n" },
        { 600, RICOH_SCAN_GRAY, 5100, 7016, 5100, 1,
          "P5\n5100 7016\n255\n" },
        { 300, RICOH_SCAN_COLOR, 2550, 3508, 7652, 3,
          "P6\n2550 3508\n255\n" },
        { 600, RICOH_SCAN_COLOR, 5100, 7016, 15300, 3,
          "P6\n5100 7016\n255\n" },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        Fixture fixture;
        RicohScanRequest request = { cases[i].dpi, cases[i].mode };
        RicohScanResult result;

        fixture_init(&fixture, cases[i].dpi, cases[i].mode,
                     cases[i].header);
        result = ricoh_scanner_scan(&fixture.scanner, &request);

        assert(result.code == RICOH_RESULT_OK);
        assert(result.state == RICOH_SCAN_STATE_COMPLETE);
        assert(result.layout.width == cases[i].width);
        assert(result.layout.height == cases[i].height);
        assert(result.layout.raw_stride == cases[i].stride);
        assert(result.layout.channels == cases[i].channels);
        assert(result.received_bytes == result.layout.raw_bytes);
        assert(fixture.sink.raw_bytes == result.layout.raw_bytes);
        assert(fixture.sink.output_rows == result.layout.height);
        assert(fixture.sink.committed == 1);
        assert(fixture.sink.aborted == 0);
        assert(fixture.transport.started == 1);
        assert(fixture.transport.stopped >= 1);
        assert(fixture.lock.timeout_ms == 1250);
        assert(saw_state(&fixture.callbacks, RICOH_SCAN_STATE_LOCKING));
        assert(saw_state(&fixture.callbacks, RICOH_SCAN_STATE_SCANNING));
        assert(saw_state(&fixture.callbacks, RICOH_SCAN_STATE_FINALIZING));
        assert_success_states(&fixture.callbacks);
        assert_released(&fixture);
    }
}

static void test_invalid_requests_do_not_touch_dependencies(void)
{
    RicohScanLayout layout;
    Fixture fixture;
    RicohScanRequest invalid_dpi = { 301, RICOH_SCAN_GRAY };
    RicohScanRequest invalid_mode = { 300, (RicohScanMode)99 };
    RicohScanResult result;

    fixture_init(&fixture, 300, RICOH_SCAN_GRAY,
                 "P5\n2550 3508\n255\n");
    assert(ricoh_scan_layout(301, RICOH_SCAN_GRAY, &layout) ==
           RICOH_RESULT_INVALID_DPI);
    assert(ricoh_scan_layout(300, (RicohScanMode)99, &layout) ==
           RICOH_RESULT_INVALID_MODE);
    assert(ricoh_scan_layout(300, RICOH_SCAN_GRAY, NULL) ==
           RICOH_RESULT_INVALID_ARGUMENT);

    result = ricoh_scanner_scan(&fixture.scanner, &invalid_dpi);
    assert(result.code == RICOH_RESULT_INVALID_DPI);
    result = ricoh_scanner_scan(&fixture.scanner, &invalid_mode);
    assert(result.code == RICOH_RESULT_INVALID_MODE);
    assert(fixture.lock.acquired == 0);
    assert(fixture.transport.opened == 0);
    assert(fixture.sink.begun == 0);
}

static void test_busy_missing_and_access_results_are_structured(void)
{
    static const struct {
        int fail_lock;
        RicohResultCode code;
    } cases[] = {
        { 1, RICOH_RESULT_BUSY },
        { 0, RICOH_RESULT_NO_DEVICE },
        { 0, RICOH_RESULT_ACCESS_DENIED },
        { 0, RICOH_RESULT_BUSY },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        Fixture fixture;
        RicohScanRequest request = { 300, RICOH_SCAN_GRAY };
        RicohScanResult result;

        fixture_init(&fixture, 300, RICOH_SCAN_GRAY,
                     "P5\n2550 3508\n255\n");
        if (cases[i].fail_lock)
            fixture.lock.acquire_result = cases[i].code;
        else
            fixture.transport.open_result = cases[i].code;
        result = ricoh_scanner_scan(&fixture.scanner, &request);
        assert(result.code == cases[i].code);
        assert(result.state == RICOH_SCAN_STATE_FAILED);
        assert(fixture.sink.committed == 0);
        assert(fixture.sink.aborted == 0);
        if (cases[i].fail_lock) {
            assert(fixture.lock.released == 0);
            assert(fixture.transport.opened == 0);
        } else {
            assert(fixture.lock.released == 1);
            assert(fixture.transport.closed == 0);
        }
    }
}

static void test_status_timeout_recovers_once_before_scanning(void)
{
    Fixture fixture;
    RicohScanRequest request = { 300, RICOH_SCAN_GRAY };
    RicohScanResult result;

    fixture_init(&fixture, 300, RICOH_SCAN_GRAY,
                 "P5\n2550 3508\n255\n");
    fixture.transport.status_timeouts = 1;
    result = ricoh_scanner_scan(&fixture.scanner, &request);

    assert(result.code == RICOH_RESULT_OK);
    assert(result.recovery_attempted);
    assert(result.recovery_succeeded);
    assert(fixture.transport.clear_count >= 2);
    assert(fixture.transport.stopped >= 2);
    assert(saw_state(&fixture.callbacks, RICOH_SCAN_STATE_RECOVERING));
}

static void test_setup_short_write_stops_and_cleans_partial_output(void)
{
    Fixture fixture;
    RicohScanRequest request = { 300, RICOH_SCAN_GRAY };
    RicohScanResult result;

    fixture_init(&fixture, 300, RICOH_SCAN_GRAY,
                 "P5\n2550 3508\n255\n");
    fixture.transport.fail_write_at = 3;
    fixture.transport.fail_write_result = RICOH_RESULT_SHORT_TRANSFER;
    result = ricoh_scanner_scan(&fixture.scanner, &request);

    assert(result.code == RICOH_RESULT_SHORT_TRANSFER);
    assert(result.state == RICOH_SCAN_STATE_FAILED);
    assert(fixture.transport.started == 0);
    assert(fixture.transport.stopped >= 1);
    assert(fixture.sink.aborted == 1);
    assert_released(&fixture);
}

static void test_scan_transfer_failures_recover_and_remove_partials(void)
{
    static const RicohResultCode expected[] = {
        RICOH_RESULT_DEVICE_GONE,
        RICOH_RESULT_OVERFLOW,
        RICOH_RESULT_TIMEOUT,
    };

    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        Fixture fixture;
        RicohScanRequest request = { 300, RICOH_SCAN_GRAY };
        RicohScanResult result;

        fixture_init(&fixture, 300, RICOH_SCAN_GRAY,
                     "P5\n2550 3508\n255\n");
        fixture.transport.detached_during_scan =
            expected[i] == RICOH_RESULT_DEVICE_GONE;
        fixture.transport.overflow_during_scan =
            expected[i] == RICOH_RESULT_OVERFLOW;
        fixture.transport.always_timeout_scan =
            expected[i] == RICOH_RESULT_TIMEOUT;
        result = ricoh_scanner_scan(&fixture.scanner, &request);
        assert(result.code == expected[i]);
        assert(result.state == RICOH_SCAN_STATE_FAILED);
        assert(fixture.transport.stopped >= 1);
        assert(fixture.sink.committed == 0);
        assert(fixture.sink.aborted == 1);
        assert_released(&fixture);
    }
}

static void test_cancel_at_start_middle_and_end_is_safe(void)
{
    static const struct {
        RicohScanState state;
        size_t completed;
    } cases[] = {
        { RICOH_SCAN_STATE_STARTING, 0 },
        { RICOH_SCAN_STATE_SCANNING, 4000000 },
        { RICOH_SCAN_STATE_SCANNING, 8946016 },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        Fixture fixture;
        RicohScanRequest request = { 300, RICOH_SCAN_GRAY };
        RicohScanResult result;

        fixture_init(&fixture, 300, RICOH_SCAN_GRAY,
                     "P5\n2550 3508\n255\n");
        fixture.callbacks.cancel_state = cases[i].state;
        fixture.callbacks.cancel_at = cases[i].completed;
        result = ricoh_scanner_scan(&fixture.scanner, &request);
        assert(result.code == RICOH_RESULT_CANCELLED);
        assert(result.state == RICOH_SCAN_STATE_CANCELLED);
        assert(fixture.sink.committed == 0);
        assert(fixture.sink.aborted == 1);
        if (fixture.transport.started)
            assert(fixture.transport.stopped >= 1);
        assert_released(&fixture);
    }
}

static void test_cancel_before_lock_never_touches_device_or_output(void)
{
    Fixture fixture;
    RicohScanRequest request = { 300, RICOH_SCAN_GRAY };
    RicohScanResult result;

    fixture_init(&fixture, 300, RICOH_SCAN_GRAY,
                 "P5\n2550 3508\n255\n");
    fixture.callbacks.cancel_state = RICOH_SCAN_STATE_LOCKING;
    result = ricoh_scanner_scan(&fixture.scanner, &request);

    assert(result.code == RICOH_RESULT_CANCELLED);
    assert(result.state == RICOH_SCAN_STATE_CANCELLED);
    assert(fixture.lock.acquired == 0);
    assert(fixture.transport.opened == 0);
    assert(fixture.sink.begun == 0);
}

static void test_storage_and_final_output_failures_are_distinct(void)
{
    static const struct {
        int phase;
        RicohResultCode code;
    } cases[] = {
        { 0, RICOH_RESULT_TEMP_IO },
        { 1, RICOH_RESULT_DISK_FULL },
        { 2, RICOH_RESULT_TEMP_IO },
        { 3, RICOH_RESULT_OUTPUT_IO },
        { 4, RICOH_RESULT_DISK_FULL },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        Fixture fixture;
        RicohScanRequest request = { 300, RICOH_SCAN_GRAY };
        RicohScanResult result;

        fixture_init(&fixture, 300, RICOH_SCAN_GRAY,
                     "P5\n2550 3508\n255\n");
        if (cases[i].phase == 0)
            fixture.sink.begin_result = cases[i].code;
        else if (cases[i].phase == 1)
            fixture.sink.raw_write_result = cases[i].code;
        else if (cases[i].phase == 2)
            fixture.sink.raw_read_result = cases[i].code;
        else if (cases[i].phase == 3)
            fixture.sink.output_write_result = cases[i].code;
        else
            fixture.sink.commit_result = cases[i].code;

        result = ricoh_scanner_scan(&fixture.scanner, &request);
        assert(result.code == cases[i].code);
        assert(result.state == RICOH_SCAN_STATE_FAILED);
        assert(fixture.sink.committed == (cases[i].phase == 4));
        assert(fixture.sink.aborted == 1);
        assert_released(&fixture);
    }
}

static void test_probe_and_recovery_use_same_lock_and_transport(void)
{
    Fixture fixture;
    RicohScanResult result;

    fixture_init(&fixture, 300, RICOH_SCAN_GRAY,
                 "P5\n2550 3508\n255\n");
    result = ricoh_scanner_probe(&fixture.scanner);

    assert(result.code == RICOH_RESULT_OK);
    assert(result.state == RICOH_SCAN_STATE_COMPLETE);
    assert(result.capabilities.present);
    assert(result.capabilities.max_width_mils == 8500);
    assert(result.capabilities.max_height_mils == 11700);
    assert(result.capabilities.x_resolution == 300);
    assert(result.capabilities.bytes_per_line == 2552);
    assert_released(&fixture);

    fixture_init(&fixture, 300, RICOH_SCAN_GRAY,
                 "P5\n2550 3508\n255\n");
    result = ricoh_scanner_recover(&fixture.scanner);
    assert(result.code == RICOH_RESULT_OK);
    assert(result.recovery_attempted);
    assert(result.recovery_succeeded);
    assert(fixture.transport.clear_count >= 2);
    assert(fixture.transport.stopped == 1);
    assert_released(&fixture);
}

static void test_failed_preflight_recovery_uses_reset_then_reports_failure(void)
{
    Fixture recovered;
    Fixture failed;
    RicohScanRequest request = { 300, RICOH_SCAN_GRAY };
    RicohScanResult result;

    fixture_init(&recovered, 300, RICOH_SCAN_GRAY,
                 "P5\n2550 3508\n255\n");
    recovered.transport.status_timeouts = 1;
    recovered.transport.clear_failures = 2;
    recovered.transport.clear_result = RICOH_RESULT_TIMEOUT;
    result = ricoh_scanner_scan(&recovered.scanner, &request);
    assert(result.code == RICOH_RESULT_OK);
    assert(result.recovery_attempted);
    assert(result.recovery_succeeded);
    assert(recovered.transport.reset_count >= 1);

    fixture_init(&failed, 300, RICOH_SCAN_GRAY,
                 "P5\n2550 3508\n255\n");
    failed.transport.status_timeouts = 1;
    failed.transport.clear_failures = 8;
    failed.transport.clear_result = RICOH_RESULT_TIMEOUT;
    failed.transport.reset_result = RICOH_RESULT_DEVICE_GONE;
    result = ricoh_scanner_scan(&failed.scanner, &request);
    assert(result.code == RICOH_RESULT_RECOVERY_FAILED);
    assert(result.state == RICOH_SCAN_STATE_FAILED);
    assert(result.recovery_attempted);
    assert(!result.recovery_succeeded);
    assert(failed.transport.started == 0);
    assert(failed.sink.committed == 0);
    assert_released(&failed);
}

static void test_empty_status_is_protocol_and_short_empty_scan_is_short(void)
{
    Fixture protocol;
    Fixture empty;
    RicohScanRequest request = { 300, RICOH_SCAN_GRAY };
    RicohScanResult result;

    fixture_init(&protocol, 300, RICOH_SCAN_GRAY,
                 "P5\n2550 3508\n255\n");
    protocol.transport.empty_status_replies = 2;
    result = ricoh_scanner_scan(&protocol.scanner, &request);
    assert(result.code == RICOH_RESULT_PROTOCOL);
    assert(result.recovery_attempted);
    assert(result.recovery_succeeded);
    assert(protocol.transport.started == 0);
    assert(protocol.sink.begun == 0);
    assert(protocol.sink.aborted == 0);
    assert_released(&protocol);

    fixture_init(&empty, 300, RICOH_SCAN_GRAY,
                 "P5\n2550 3508\n255\n");
    empty.transport.always_empty_scan = 1;
    result = ricoh_scanner_scan(&empty.scanner, &request);
    assert(result.code == RICOH_RESULT_SHORT_TRANSFER);
    assert(empty.transport.started == 1);
    assert(empty.sink.aborted == 1);
    assert_released(&empty);
}

static void test_overflow_extra_bytes_and_scan_short_code_are_distinct(void)
{
    Fixture overflow;
    Fixture short_read;
    RicohScanRequest request = { 300, RICOH_SCAN_GRAY };
    RicohScanResult result;

    fixture_init(&overflow, 300, RICOH_SCAN_GRAY,
                 "P5\n2550 3508\n255\n");
    overflow.transport.overflow_extra_bytes = 1;
    result = ricoh_scanner_scan(&overflow.scanner, &request);
    assert(result.code == RICOH_RESULT_OVERFLOW);
    assert(overflow.sink.aborted == 1);
    assert_released(&overflow);

    fixture_init(&short_read, 300, RICOH_SCAN_GRAY,
                 "P5\n2550 3508\n255\n");
    short_read.transport.fail_scan_read = RICOH_RESULT_SHORT_TRANSFER;
    result = ricoh_scanner_scan(&short_read.scanner, &request);
    assert(result.code == RICOH_RESULT_SHORT_TRANSFER);
    assert(short_read.sink.aborted == 1);
    assert_released(&short_read);
}

static void test_cancel_during_finalize_aborts_uncommitted_output(void)
{
    Fixture fixture;
    RicohScanRequest request = { 300, RICOH_SCAN_GRAY };
    RicohScanResult result;

    fixture_init(&fixture, 300, RICOH_SCAN_GRAY,
                 "P5\n2550 3508\n255\n");
    fixture.callbacks.cancel_state = RICOH_SCAN_STATE_FINALIZING;
    result = ricoh_scanner_scan(&fixture.scanner, &request);
    assert(result.code == RICOH_RESULT_CANCELLED);
    assert(result.state == RICOH_SCAN_STATE_CANCELLED);
    assert(result.received_bytes == result.layout.raw_bytes);
    assert(fixture.sink.committed == 0);
    assert(fixture.sink.aborted == 1);
    assert(fixture.transport.stopped >= 1);
    assert_released(&fixture);
}

static void test_failed_scan_can_be_retried_explicitly(void)
{
    Fixture fixture;
    RicohScanRequest request = { 300, RICOH_SCAN_GRAY };
    RicohScanResult first;
    RicohScanResult second;

    fixture_init(&fixture, 300, RICOH_SCAN_GRAY,
                 "P5\n2550 3508\n255\n");
    fixture.transport.detached_during_scan = 1;
    first = ricoh_scanner_scan(&fixture.scanner, &request);
    assert(first.code == RICOH_RESULT_DEVICE_GONE);
    assert(fixture.transport.started == 1);
    assert(fixture.sink.aborted == 1);

    fixture.transport.detached_during_scan = 0;
    fixture.transport.scan_offset = 0;
    fixture.transport.started = 0;
    fixture.transport.stopped = 0;
    fixture.sink.raw_bytes = 0;
    fixture.sink.output_bytes = 0;
    fixture.sink.output_rows = 0;
    fixture.sink.committed = 0;
    fixture.sink.aborted = 0;
    fixture.callbacks.state_count = 0;
    second = ricoh_scanner_scan(&fixture.scanner, &request);
    assert(second.code == RICOH_RESULT_OK);
    assert(second.state == RICOH_SCAN_STATE_COMPLETE);
    assert(fixture.sink.committed == 1);
    assert(fixture.lock.released == 2);
    assert(fixture.transport.closed == 2);
}

static void test_failed_read_with_cancel_is_cancelled_then_stopped(void)
{
    Fixture fixture;
    RicohScanRequest request = { 300, RICOH_SCAN_GRAY };
    RicohScanResult result;

    fixture_init(&fixture, 300, RICOH_SCAN_GRAY,
                 "P5\n2550 3508\n255\n");
    fixture.transport.fail_scan_read = RICOH_RESULT_PROTOCOL;
    fixture.callbacks.cancel_state = RICOH_SCAN_STATE_SCANNING;
    result = ricoh_scanner_scan(&fixture.scanner, &request);
    assert(result.code == RICOH_RESULT_CANCELLED);
    assert(result.state == RICOH_SCAN_STATE_CANCELLED);
    assert(fixture.transport.stopped >= 1);
    assert(fixture.sink.aborted == 1);
    assert_released(&fixture);
}

static void test_status_text_is_structured_and_privacy_safe(void)
{
    RicohScanResult result;
    char text[256];
    char json[256];

    memset(&result, 0, sizeof(result));
    result.code = RICOH_RESULT_OK;
    result.state = RICOH_SCAN_STATE_COMPLETE;
    result.capabilities.present = 1;
    result.capabilities.max_width_mils = 8500;
    result.capabilities.max_height_mils = 11700;
    result.capabilities.x_resolution = 300;
    result.capabilities.y_resolution = 300;
    result.capabilities.mode = 1;
    result.capabilities.image_size = 8946016;
    result.capabilities.bytes_per_line = 2552;
    assert(ricoh_format_status_text(&result, text, sizeof(text)) > 0);
    assert(strstr(text, "ready"));
    assert(strstr(text, "max-width-mils=8500"));
    assert(strstr(text, "bytes-per-line=2552"));
    assert(!strstr(text, "/"));
    assert(ricoh_format_status_json(&result, json, sizeof(json)) > 0);
    assert(strstr(json, "\"type\":\"scan-status\""));
    assert(strstr(json, "\"maxWidthMils\":8500"));
}

static void test_missing_contract_and_privacy_safe_diagnostics(void)
{
    RicohScanRequest request = { 300, RICOH_SCAN_GRAY };
    RicohScanResult result = ricoh_scanner_scan(NULL, &request);
    static const char *const forbidden[] = {
        "/", "\\", "Users", "serial", ".pgm", ".ppm", "/tmp"
    };

    assert(result.code == RICOH_RESULT_INVALID_ARGUMENT);
    assert(result.state == RICOH_SCAN_STATE_FAILED);

    for (int code = 0; code <= (int)RICOH_RESULT_INTERNAL; code++) {
        const char *text = ricoh_result_string((RicohResultCode)code);
        assert(text && text[0]);
        assert(strcmp(text, "unknown error") != 0);
        for (size_t i = 0; i < sizeof(forbidden) / sizeof(forbidden[0]); i++)
            assert(strstr(text, forbidden[i]) == NULL);
    }
    for (int state = 0; state <= (int)RICOH_SCAN_STATE_FAILED; state++) {
        const char *text = ricoh_scan_state_string((RicohScanState)state);
        assert(text && text[0]);
        assert(strcmp(text, "unknown") != 0);
        for (size_t i = 0; i < sizeof(forbidden) / sizeof(forbidden[0]); i++)
            assert(strstr(text, forbidden[i]) == NULL);
    }
}

int main(void)
{
    test_exact_hardware_layouts_and_orientation();
    test_invalid_requests_do_not_touch_dependencies();
    test_busy_missing_and_access_results_are_structured();
    test_status_timeout_recovers_once_before_scanning();
    test_setup_short_write_stops_and_cleans_partial_output();
    test_scan_transfer_failures_recover_and_remove_partials();
    test_cancel_at_start_middle_and_end_is_safe();
    test_cancel_before_lock_never_touches_device_or_output();
    test_storage_and_final_output_failures_are_distinct();
    test_probe_and_recovery_use_same_lock_and_transport();
    test_failed_preflight_recovery_uses_reset_then_reports_failure();
    test_empty_status_is_protocol_and_short_empty_scan_is_short();
    test_overflow_extra_bytes_and_scan_short_code_are_distinct();
    test_cancel_during_finalize_aborts_uncommitted_output();
    test_failed_scan_can_be_retried_explicitly();
    test_failed_read_with_cancel_is_cancelled_then_stopped();
    test_status_text_is_structured_and_privacy_safe();
    test_missing_contract_and_privacy_safe_diagnostics();
    puts("ricoh scanner library tests passed");
    return 0;
}

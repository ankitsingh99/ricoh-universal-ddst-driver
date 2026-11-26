#include "ricoh_scanner.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RICOH_COMMAND_TIMEOUT_MS 8000U
#define RICOH_FIRST_READ_TIMEOUT_MS 60000U
#define RICOH_SCAN_READ_TIMEOUT_MS 6000U
#define RICOH_DRAIN_TIMEOUT_MS 250U
#define RICOH_TRANSFER_SIZE 65536U
#define RICOH_DRAIN_READS 64U

typedef struct {
    RicohScanner *scanner;
    RicohResultCode last_code;
    int system_code;
} ProtocolBridge;

static RicohScanResult result_for(RicohResultCode code,
                                  RicohScanState state)
{
    RicohScanResult result;

    memset(&result, 0, sizeof(result));
    result.code = code;
    result.state = state;
    return result;
}

static void emit_progress(RicohScanner *scanner, RicohScanState state,
                          size_t completed, size_t total,
                          uint32_t rows_completed, uint32_t rows_total)
{
    RicohScanProgress progress;

    if (!scanner || !scanner->callbacks.progress)
        return;
    progress.state = state;
    progress.completed = completed;
    progress.total = total;
    progress.rows_completed = rows_completed;
    progress.rows_total = rows_total;
    scanner->callbacks.progress(scanner->callbacks.context, &progress);
}

static int is_cancelled(const RicohScanner *scanner)
{
    return scanner && scanner->callbacks.should_cancel &&
           scanner->callbacks.should_cancel(scanner->callbacks.context);
}

static RicohResultCode write_exact(RicohScanner *scanner,
                                   const uint8_t *data, size_t length,
                                   int *system_code)
{
    RicohTransfer transfer;

    transfer = scanner->transport.write(scanner->transport.context, data,
                                        length,
                                        RICOH_COMMAND_TIMEOUT_MS);
    if (system_code)
        *system_code = transfer.system_code;
    if (transfer.code != RICOH_RESULT_OK)
        return transfer.code;
    return transfer.bytes == length ? RICOH_RESULT_OK
                                    : RICOH_RESULT_SHORT_TRANSFER;
}

static int bridge_write(void *context, const uint8_t *data, size_t length)
{
    ProtocolBridge *bridge = context;
    RicohTransfer transfer = bridge->scanner->transport.write(
        bridge->scanner->transport.context, data, length,
        RICOH_COMMAND_TIMEOUT_MS);

    bridge->last_code = transfer.code;
    bridge->system_code = transfer.system_code;
    if (transfer.code != RICOH_RESULT_OK)
        return -1;
    return transfer.bytes > (size_t)INT32_MAX ? -1 : (int)transfer.bytes;
}

static int bridge_read(void *context, uint8_t *data, size_t length,
                       int timeout_ms)
{
    ProtocolBridge *bridge = context;
    RicohTransfer transfer = bridge->scanner->transport.read(
        bridge->scanner->transport.context, data, length,
        (unsigned)timeout_ms);

    bridge->last_code = transfer.code;
    bridge->system_code = transfer.system_code;
    if (transfer.code != RICOH_RESULT_OK)
        return -1;
    return transfer.bytes > (size_t)INT32_MAX ? -1 : (int)transfer.bytes;
}

static RicohResultCode send_setup(RicohScanner *scanner,
                                  const RicohScanRequest *request,
                                  int *system_code)
{
    ProtocolBridge bridge;
    RicohTransport protocol;

    memset(&bridge, 0, sizeof(bridge));
    bridge.scanner = scanner;
    protocol.context = &bridge;
    protocol.write = bridge_write;
    protocol.read = bridge_read;
    if (ricoh_send_scan_setup(&protocol, request->dpi, request->mode) == 0)
        return RICOH_RESULT_OK;
    if (system_code)
        *system_code = bridge.system_code;
    return bridge.last_code == RICOH_RESULT_OK
               ? RICOH_RESULT_SHORT_TRANSFER
               : bridge.last_code;
}

static RicohResultCode send_opcode(RicohScanner *scanner, uint32_t opcode,
                                   int *system_code)
{
    uint8_t command[4] = {
        (uint8_t)opcode,
        (uint8_t)(opcode >> 8),
        (uint8_t)(opcode >> 16),
        (uint8_t)(opcode >> 24)
    };

    return write_exact(scanner, command, sizeof(command), system_code);
}

static RicohResultCode check_status(RicohScanner *scanner,
                                    int *system_code)
{
    uint8_t reply[8];
    RicohTransfer transfer;
    RicohResultCode code;

    code = send_opcode(scanner, RICOH_OP_GET_STATUS, system_code);
    if (code != RICOH_RESULT_OK)
        return code;
    transfer = scanner->transport.read(scanner->transport.context, reply,
                                       sizeof(reply),
                                       RICOH_COMMAND_TIMEOUT_MS);
    if (system_code)
        *system_code = transfer.system_code;
    if (transfer.code != RICOH_RESULT_OK)
        return transfer.code;
    if (transfer.bytes == 0)
        return RICOH_RESULT_PROTOCOL;
    if (transfer.bytes > sizeof(reply))
        return RICOH_RESULT_OVERFLOW;
    return RICOH_RESULT_OK;
}

static uint32_t read_le32(const uint8_t *data)
{
    return (uint32_t)data[0] | ((uint32_t)data[1] << 8) |
           ((uint32_t)data[2] << 16) | ((uint32_t)data[3] << 24);
}

int ricoh_parse_get_parameter(const uint8_t *data, size_t length,
                              RicohScanCapabilities *capabilities)
{
    if (!data || !capabilities || length < RICOH_GET_PARAMETER_SIZE)
        return 0;
    memset(capabilities, 0, sizeof(*capabilities));
    capabilities->present = 1;
    capabilities->max_width_mils = read_le32(data);
    capabilities->max_height_mils = read_le32(data + 4);
    capabilities->x_resolution = read_le32(data + 8);
    capabilities->y_resolution = read_le32(data + 12);
    capabilities->mode = read_le32(data + 16);
    capabilities->image_size = read_le32(data + 20);
    capabilities->bytes_per_line = read_le32(data + 24);
    capabilities->x_resolution_repeat = read_le32(data + 28);
    capabilities->y_resolution_repeat = read_le32(data + 32);
    return 1;
}

static RicohResultCode read_parameters(RicohScanner *scanner,
                                       RicohScanCapabilities *capabilities,
                                       int *system_code)
{
    uint8_t reply[RICOH_GET_PARAMETER_SIZE];
    RicohTransfer transfer;
    RicohResultCode code;

    code = send_opcode(scanner, RICOH_OP_GET_PARAMETER, system_code);
    if (code != RICOH_RESULT_OK)
        return code;
    transfer = scanner->transport.read(scanner->transport.context, reply,
                                       sizeof(reply),
                                       RICOH_COMMAND_TIMEOUT_MS);
    if (system_code)
        *system_code = transfer.system_code;
    if (transfer.code != RICOH_RESULT_OK)
        return transfer.code;
    if (transfer.bytes < RICOH_GET_PARAMETER_SIZE)
        return RICOH_RESULT_SHORT_TRANSFER;
    if (transfer.bytes > sizeof(reply))
        return RICOH_RESULT_OVERFLOW;
    if (!ricoh_parse_get_parameter(reply, transfer.bytes, capabilities))
        return RICOH_RESULT_PROTOCOL;
    return RICOH_RESULT_OK;
}

static RicohResultCode drain_input(RicohScanner *scanner, uint8_t *buffer,
                                   size_t capacity)
{
    for (unsigned read_index = 0; read_index < RICOH_DRAIN_READS;
         read_index++) {
        RicohTransfer transfer = scanner->transport.read(
            scanner->transport.context, buffer, capacity,
            RICOH_DRAIN_TIMEOUT_MS);

        if (transfer.code == RICOH_RESULT_TIMEOUT || transfer.bytes == 0)
            return RICOH_RESULT_OK;
        if (transfer.code != RICOH_RESULT_OK)
            return transfer.code;
        if (transfer.bytes > capacity)
            return RICOH_RESULT_OVERFLOW;
    }
    return RICOH_RESULT_TIMEOUT;
}

static RicohResultCode recover_open_device(RicohScanner *scanner,
                                           uint8_t *buffer,
                                           int *system_code)
{
    RicohResultCode first_error = RICOH_RESULT_OK;
    RicohResultCode code;

    emit_progress(scanner, RICOH_SCAN_STATE_RECOVERING, 0, 0, 0, 0);
    if (scanner->transport.clear_halts) {
        code = scanner->transport.clear_halts(scanner->transport.context);
        if (code != RICOH_RESULT_OK && first_error == RICOH_RESULT_OK)
            first_error = code;
    }
    code = send_opcode(scanner, RICOH_OP_STOP_SCAN, system_code);
    if (code != RICOH_RESULT_OK && first_error == RICOH_RESULT_OK)
        first_error = code;
    emit_progress(scanner, RICOH_SCAN_STATE_DRAINING, 0, 0, 0, 0);
    code = drain_input(scanner, buffer, RICOH_TRANSFER_SIZE);
    if (code != RICOH_RESULT_OK && first_error == RICOH_RESULT_OK)
        first_error = code;
    if (scanner->transport.clear_halts) {
        code = scanner->transport.clear_halts(scanner->transport.context);
        if (code != RICOH_RESULT_OK && first_error == RICOH_RESULT_OK)
            first_error = code;
    }
    if (first_error != RICOH_RESULT_OK && scanner->transport.reset) {
        code = scanner->transport.reset(scanner->transport.context);
        if (code == RICOH_RESULT_OK)
            return RICOH_RESULT_OK;
    }
    return first_error;
}

static RicohResultCode stop_open_device(RicohScanner *scanner,
                                        uint8_t *buffer, int *system_code)
{
    RicohResultCode first_error;
    RicohResultCode code;

    emit_progress(scanner, RICOH_SCAN_STATE_STOPPING, 0, 0, 0, 0);
    first_error = send_opcode(scanner, RICOH_OP_STOP_SCAN, system_code);
    emit_progress(scanner, RICOH_SCAN_STATE_DRAINING, 0, 0, 0, 0);
    code = drain_input(scanner, buffer, RICOH_TRANSFER_SIZE);
    if (first_error == RICOH_RESULT_OK && code != RICOH_RESULT_OK)
        first_error = code;
    if (scanner->transport.clear_halts) {
        code = scanner->transport.clear_halts(scanner->transport.context);
        if (first_error == RICOH_RESULT_OK && code != RICOH_RESULT_OK)
            first_error = code;
    }
    if (first_error != RICOH_RESULT_OK && scanner->transport.reset)
        (void)scanner->transport.reset(scanner->transport.context);
    return first_error;
}

static int scanner_contract_valid(const RicohScanner *scanner,
                                  int needs_sink)
{
    if (!scanner || !scanner->transport.open ||
        !scanner->transport.close || !scanner->transport.write ||
        !scanner->transport.read || !scanner->lock.acquire ||
        !scanner->lock.release)
        return 0;
    if (needs_sink &&
        (!scanner->sink.begin || !scanner->sink.write_raw ||
         !scanner->sink.read_raw_at || !scanner->sink.write_output ||
         !scanner->sink.commit || !scanner->sink.abort))
        return 0;
    return 1;
}

static RicohResultCode acquire_and_open(RicohScanner *scanner,
                                        int *locked, int *opened)
{
    RicohResultCode code;

    emit_progress(scanner, RICOH_SCAN_STATE_LOCKING, 0, 0, 0, 0);
    if (is_cancelled(scanner))
        return RICOH_RESULT_CANCELLED;
    code = scanner->lock.acquire(scanner->lock.context,
                                 scanner->lock_timeout_ms);
    if (code != RICOH_RESULT_OK)
        return code;
    *locked = 1;
    if (is_cancelled(scanner))
        return RICOH_RESULT_CANCELLED;
    emit_progress(scanner, RICOH_SCAN_STATE_OPENING, 0, 0, 0, 0);
    if (is_cancelled(scanner))
        return RICOH_RESULT_CANCELLED;
    code = scanner->transport.open(scanner->transport.context);
    if (code == RICOH_RESULT_OK)
        *opened = 1;
    return code;
}

static void close_and_unlock(RicohScanner *scanner, int opened, int locked)
{
    if (opened)
        scanner->transport.close(scanner->transport.context);
    if (locked)
        scanner->lock.release(scanner->lock.context);
}

RicohResultCode ricoh_scan_layout(int dpi, RicohScanMode mode,
                                  RicohScanLayout *layout)
{
    uint32_t scale;
    size_t pixel_row;

    if (!layout)
        return RICOH_RESULT_INVALID_ARGUMENT;
    if (dpi != 300 && dpi != 600)
        return RICOH_RESULT_INVALID_DPI;
    if (mode != RICOH_SCAN_GRAY && mode != RICOH_SCAN_COLOR)
        return RICOH_RESULT_INVALID_MODE;
    memset(layout, 0, sizeof(*layout));
    scale = (uint32_t)dpi / 300U;
    layout->dpi = dpi;
    layout->mode = mode;
    layout->width = 2550U * scale;
    layout->height = 3508U * scale;
    layout->channels = mode == RICOH_SCAN_COLOR ? 3 : 1;
    pixel_row = (size_t)layout->width * layout->channels;
    if (dpi == 300)
        layout->raw_stride = pixel_row + 2;
    else
        layout->raw_stride = pixel_row;
    if (layout->height > SIZE_MAX / layout->raw_stride ||
        layout->height > SIZE_MAX / pixel_row)
        return RICOH_RESULT_INVALID_LAYOUT;
    layout->raw_bytes = layout->raw_stride * layout->height;
    layout->output_bytes = pixel_row * layout->height;
    return RICOH_RESULT_OK;
}

RicohScanResult ricoh_scanner_probe(RicohScanner *scanner)
{
    RicohScanResult result =
        result_for(RICOH_RESULT_INVALID_ARGUMENT, RICOH_SCAN_STATE_FAILED);
    int locked = 0;
    int opened = 0;

    if (!scanner_contract_valid(scanner, 0))
        return result;
    result.code = acquire_and_open(scanner, &locked, &opened);
    if (result.code == RICOH_RESULT_OK) {
        emit_progress(scanner, RICOH_SCAN_STATE_CHECKING, 0, 0, 0, 0);
        result.code = check_status(scanner, &result.system_code);
        if (result.code == RICOH_RESULT_OK)
            result.code = read_parameters(scanner, &result.capabilities,
                                          &result.system_code);
    }
    close_and_unlock(scanner, opened, locked);
    result.state = result.code == RICOH_RESULT_OK
                       ? RICOH_SCAN_STATE_COMPLETE
                       : RICOH_SCAN_STATE_FAILED;
    emit_progress(scanner, result.state, 0, 0, 0, 0);
    return result;
}

RicohScanResult ricoh_scanner_recover(RicohScanner *scanner)
{
    RicohScanResult result =
        result_for(RICOH_RESULT_INVALID_ARGUMENT, RICOH_SCAN_STATE_FAILED);
    uint8_t *buffer;
    int locked = 0;
    int opened = 0;

    if (!scanner_contract_valid(scanner, 0))
        return result;
    buffer = malloc(RICOH_TRANSFER_SIZE);
    if (!buffer) {
        result.code = RICOH_RESULT_NO_MEMORY;
        return result;
    }
    result.code = acquire_and_open(scanner, &locked, &opened);
    if (result.code == RICOH_RESULT_OK) {
        result.recovery_attempted = 1;
        result.code =
            recover_open_device(scanner, buffer, &result.system_code);
        result.recovery_succeeded = result.code == RICOH_RESULT_OK;
    }
    close_and_unlock(scanner, opened, locked);
    free(buffer);
    result.state = result.code == RICOH_RESULT_OK
                       ? RICOH_SCAN_STATE_COMPLETE
                       : RICOH_SCAN_STATE_FAILED;
    emit_progress(scanner, result.state, 0, 0, 0, 0);
    return result;
}

static void reverse_row(uint8_t *row, size_t pixels, size_t channels)
{
    for (size_t left = 0, right = pixels - 1; left < right;
         left++, right--) {
        for (size_t channel = 0; channel < channels; channel++) {
            uint8_t value = row[left * channels + channel];
            row[left * channels + channel] =
                row[right * channels + channel];
            row[right * channels + channel] = value;
        }
    }
}

static RicohResultCode finalize_image(RicohScanner *scanner,
                                      const RicohScanLayout *layout,
                                      uint8_t *row)
{
    char header[64];
    int header_length;
    size_t row_bytes = (size_t)layout->width * layout->channels;
    RicohResultCode code;

    header_length = snprintf(header, sizeof(header), "P%d\n%u %u\n255\n",
                             layout->channels == 3 ? 6 : 5,
                             layout->width, layout->height);
    if (header_length < 0 || (size_t)header_length >= sizeof(header))
        return RICOH_RESULT_INTERNAL;
    code = scanner->sink.write_output(
        scanner->sink.context, (const uint8_t *)header,
        (size_t)header_length);
    if (code != RICOH_RESULT_OK)
        return code;

    for (uint32_t destination_row = 0;
         destination_row < layout->height; destination_row++) {
        uint32_t source_row = layout->height - destination_row - 1;
        size_t source_offset =
            (size_t)source_row * layout->raw_stride;

        if (is_cancelled(scanner))
            return RICOH_RESULT_CANCELLED;
        code = scanner->sink.read_raw_at(scanner->sink.context,
                                         source_offset, row,
                                         layout->raw_stride);
        if (code != RICOH_RESULT_OK)
            return code;
        reverse_row(row, layout->width, layout->channels);
        code = scanner->sink.write_output(scanner->sink.context, row,
                                          row_bytes);
        if (code != RICOH_RESULT_OK)
            return code;
        emit_progress(scanner, RICOH_SCAN_STATE_FINALIZING,
                      (size_t)(destination_row + 1) * row_bytes,
                      layout->output_bytes, destination_row + 1,
                      layout->height);
    }
    return scanner->sink.commit(scanner->sink.context);
}

RicohScanResult ricoh_scanner_scan(RicohScanner *scanner,
                                   const RicohScanRequest *request)
{
    RicohScanResult result =
        result_for(RICOH_RESULT_INVALID_ARGUMENT, RICOH_SCAN_STATE_FAILED);
    uint8_t *buffer = NULL;
    uint8_t *row = NULL;
    int locked = 0;
    int opened = 0;
    int sink_begun = 0;
    int configuration_started = 0;
    unsigned idle_reads = 0;
    RicohResultCode cleanup_code;

    if (!scanner_contract_valid(scanner, 1) || !request)
        return result;
    emit_progress(scanner, RICOH_SCAN_STATE_VALIDATING, 0, 0, 0, 0);
    result.code = ricoh_scan_layout(request->dpi, request->mode,
                                    &result.layout);
    if (result.code != RICOH_RESULT_OK)
        goto fail;

    buffer = malloc(RICOH_TRANSFER_SIZE);
    row = malloc(result.layout.raw_stride);
    if (!buffer || !row) {
        result.code = RICOH_RESULT_NO_MEMORY;
        goto fail;
    }

    result.code = acquire_and_open(scanner, &locked, &opened);
    if (result.code != RICOH_RESULT_OK)
        goto fail;

    emit_progress(scanner, RICOH_SCAN_STATE_CHECKING, 0, 0, 0, 0);
    result.code = check_status(scanner, &result.system_code);
    if (result.code != RICOH_RESULT_OK) {
        result.recovery_attempted = 1;
        cleanup_code =
            recover_open_device(scanner, buffer, &result.system_code);
        result.recovery_succeeded = cleanup_code == RICOH_RESULT_OK;
        if (cleanup_code != RICOH_RESULT_OK) {
            result.code = RICOH_RESULT_RECOVERY_FAILED;
            goto fail;
        }
        emit_progress(scanner, RICOH_SCAN_STATE_CHECKING, 0, 0, 0, 0);
        result.code = check_status(scanner, &result.system_code);
        if (result.code != RICOH_RESULT_OK)
            goto fail;
    }

    emit_progress(scanner, RICOH_SCAN_STATE_PREPARING_OUTPUT,
                  0, result.layout.output_bytes, 0, result.layout.height);
    sink_begun = 1;
    result.code = scanner->sink.begin(scanner->sink.context,
                                      &result.layout);
    if (result.code != RICOH_RESULT_OK)
        goto fail;

    emit_progress(scanner, RICOH_SCAN_STATE_CONFIGURING, 0,
                  result.layout.raw_bytes, 0, result.layout.height);
    configuration_started = 1;
    result.code = send_setup(scanner, request, &result.system_code);
    if (result.code != RICOH_RESULT_OK)
        goto fail;

    emit_progress(scanner, RICOH_SCAN_STATE_STARTING, 0,
                  result.layout.raw_bytes, 0, result.layout.height);
    if (is_cancelled(scanner)) {
        result.code = RICOH_RESULT_CANCELLED;
        goto fail;
    }
    if (scanner->transport.sleep_ms)
        scanner->transport.sleep_ms(scanner->transport.context, 500);
    if (is_cancelled(scanner)) {
        result.code = RICOH_RESULT_CANCELLED;
        goto fail;
    }
    result.code =
        send_opcode(scanner, RICOH_OP_START_SCAN, &result.system_code);
    if (result.code != RICOH_RESULT_OK)
        goto fail;

    emit_progress(scanner, RICOH_SCAN_STATE_SCANNING, 0,
                  result.layout.raw_bytes, 0, result.layout.height);
    while (result.received_bytes < result.layout.raw_bytes) {
        size_t remaining = result.layout.raw_bytes -
                           result.received_bytes;
        size_t wanted = remaining < RICOH_TRANSFER_SIZE
                            ? remaining
                            : RICOH_TRANSFER_SIZE;
        RicohTransfer transfer;

        if (is_cancelled(scanner)) {
            result.code = RICOH_RESULT_CANCELLED;
            goto fail;
        }
        transfer = scanner->transport.read(
            scanner->transport.context, buffer, wanted,
            result.received_bytes == 0 ? RICOH_FIRST_READ_TIMEOUT_MS
                                       : RICOH_SCAN_READ_TIMEOUT_MS);
        result.system_code = transfer.system_code;
        if (transfer.code == RICOH_RESULT_TIMEOUT ||
            (transfer.code == RICOH_RESULT_OK && transfer.bytes == 0)) {
            idle_reads++;
            if (idle_reads >=
                (scanner->max_idle_reads ? scanner->max_idle_reads : 3)) {
                result.code = transfer.code == RICOH_RESULT_TIMEOUT
                                  ? RICOH_RESULT_TIMEOUT
                                  : RICOH_RESULT_SHORT_TRANSFER;
                goto fail;
            }
            continue;
        }
        if (transfer.code != RICOH_RESULT_OK) {
            result.code = is_cancelled(scanner) ? RICOH_RESULT_CANCELLED
                                                : transfer.code;
            goto fail;
        }
        if (transfer.bytes > wanted) {
            result.code = RICOH_RESULT_OVERFLOW;
            goto fail;
        }
        idle_reads = 0;
        result.code = scanner->sink.write_raw(scanner->sink.context,
                                              buffer, transfer.bytes);
        if (result.code != RICOH_RESULT_OK)
            goto fail;
        result.received_bytes += transfer.bytes;
        emit_progress(
            scanner, RICOH_SCAN_STATE_SCANNING, result.received_bytes,
            result.layout.raw_bytes,
            (uint32_t)(result.received_bytes / result.layout.raw_stride),
            result.layout.height);
        if (is_cancelled(scanner)) {
            result.code = RICOH_RESULT_CANCELLED;
            goto fail;
        }
    }

    cleanup_code =
        stop_open_device(scanner, buffer, &result.system_code);
    configuration_started = 0;
    if (cleanup_code != RICOH_RESULT_OK) {
        result.code = RICOH_RESULT_RECOVERY_FAILED;
        goto fail;
    }

    emit_progress(scanner, RICOH_SCAN_STATE_FINALIZING, 0,
                  result.layout.output_bytes, 0, result.layout.height);
    result.code = finalize_image(scanner, &result.layout, row);
    if (result.code != RICOH_RESULT_OK)
        goto fail;
    sink_begun = 0;

    close_and_unlock(scanner, opened, locked);
    free(row);
    free(buffer);
    result.state = RICOH_SCAN_STATE_COMPLETE;
    emit_progress(scanner, result.state, result.layout.output_bytes,
                  result.layout.output_bytes, result.layout.height,
                  result.layout.height);
    return result;

fail:
    if (opened && configuration_started)
        (void)stop_open_device(scanner, buffer, &result.system_code);
    if (sink_begun)
        scanner->sink.abort(scanner->sink.context);
    close_and_unlock(scanner, opened, locked);
    free(row);
    free(buffer);
    result.state = result.code == RICOH_RESULT_CANCELLED
                       ? RICOH_SCAN_STATE_CANCELLED
                       : RICOH_SCAN_STATE_FAILED;
    emit_progress(scanner, result.state, result.received_bytes,
                  result.layout.raw_bytes, 0, result.layout.height);
    return result;
}

const char *ricoh_result_string(RicohResultCode code)
{
    static const char *const messages[] = {
        "ok",
        "invalid argument",
        "unsupported resolution",
        "unsupported scan mode",
        "invalid scan layout",
        "device busy",
        "scanner not found",
        "scanner access denied",
        "scanner disconnected",
        "short transfer",
        "transfer overflow",
        "operation timed out",
        "cancelled",
        "protocol error",
        "temporary storage error",
        "output error",
        "disk full",
        "device recovery failed",
        "out of memory",
        "internal error"
    };

    return (unsigned)code <
                   sizeof(messages) / sizeof(messages[0])
               ? messages[code]
               : "unknown error";
}

const char *ricoh_scan_state_string(RicohScanState state)
{
    static const char *const states[] = {
        "idle", "validating", "locking", "opening", "checking",
        "recovering", "preparing-output", "configuring", "starting",
        "scanning", "stopping", "draining", "finalizing", "complete",
        "cancelled", "failed"
    };

    return (unsigned)state < sizeof(states) / sizeof(states[0])
               ? states[state]
               : "unknown";
}

int ricoh_format_status_text(const RicohScanResult *result, char *buffer,
                             size_t size)
{
    if (!result || !buffer || size == 0)
        return -1;
    if (result->code != RICOH_RESULT_OK)
        return snprintf(buffer, size, "Ricoh scanner status: %s",
                        ricoh_result_string(result->code));
    if (!result->capabilities.present)
        return snprintf(buffer, size, "Ricoh scanner status: ready");
    return snprintf(
        buffer, size,
        "Ricoh scanner status: ready\n"
        "max-width-mils=%u\nmax-height-mils=%u\n"
        "x-resolution=%u\ny-resolution=%u\nmode=%u\n"
        "image-size=%u\nbytes-per-line=%u",
        result->capabilities.max_width_mils,
        result->capabilities.max_height_mils,
        result->capabilities.x_resolution,
        result->capabilities.y_resolution, result->capabilities.mode,
        result->capabilities.image_size,
        result->capabilities.bytes_per_line);
}

int ricoh_format_status_json(const RicohScanResult *result, char *buffer,
                             size_t size)
{
    if (!result || !buffer || size == 0)
        return -1;
    return snprintf(
        buffer, size,
        "{\"type\":\"scan-status\",\"code\":\"%s\",\"state\":\"%s\","
        "\"maxWidthMils\":%u,\"maxHeightMils\":%u,"
        "\"xResolution\":%u,\"yResolution\":%u,\"mode\":%u,"
        "\"imageSize\":%u,\"bytesPerLine\":%u}",
        ricoh_result_string(result->code),
        ricoh_scan_state_string(result->state),
        result->capabilities.max_width_mils,
        result->capabilities.max_height_mils,
        result->capabilities.x_resolution,
        result->capabilities.y_resolution, result->capabilities.mode,
        result->capabilities.image_size,
        result->capabilities.bytes_per_line);
}

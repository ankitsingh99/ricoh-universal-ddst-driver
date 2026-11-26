/*
 * Ricoh SP 210 scanner wire protocol.
 *
 * The ordering and payload sizes mirror RtScan32.dll:
 *   SetParameter opcode (4 bytes)
 *   parameter block (32 bytes)
 *   SetLUT opcode + 0x400 sample count (6 bytes)
 *   three 1024-byte lookup tables
 *   StartScan opcode (4 bytes)
 *
 * SetParameter, SetLUT and StartScan are write-only operations.
 */
#include "ricoh_protocol.h"

#include <string.h>

#define WIDTH_AT_300_DPI  2550U
#define HEIGHT_AT_300_DPI 3508U

static void put_le32(uint8_t *destination, uint32_t value)
{
    destination[0] = (uint8_t)value;
    destination[1] = (uint8_t)(value >> 8);
    destination[2] = (uint8_t)(value >> 16);
    destination[3] = (uint8_t)(value >> 24);
}

static int write_all(
    const RicohTransport *transport,
    const uint8_t *data,
    size_t length
)
{
    int written = transport->write(transport->context, data, length);
    return written == (int)length ? 0 : -1;
}

static int write_opcode(const RicohTransport *transport, uint32_t opcode)
{
    uint8_t command[4];
    put_le32(command, opcode);
    return write_all(transport, command, sizeof(command));
}

static void build_parameters(
    uint8_t parameters[RICOH_PARAMETER_SIZE],
    int dpi,
    RicohScanMode mode
)
{
    uint32_t scale = (uint32_t)dpi / 300U;

    memset(parameters, 0, RICOH_PARAMETER_SIZE);
    parameters[0] = 0; /* flatbed */
    parameters[1] = 1; /* fixed raw byte unit used by RtScan32 */
    parameters[2] = mode == RICOH_SCAN_COLOR ? 2 : 1; /* RGB or gray */
    put_le32(parameters + 4, (uint32_t)dpi);
    put_le32(parameters + 8, (uint32_t)dpi);
    put_le32(parameters + 12, WIDTH_AT_300_DPI * scale);
    put_le32(parameters + 16, HEIGHT_AT_300_DPI * scale);
    put_le32(parameters + 20, 0); /* left */
    put_le32(parameters + 24, 0); /* top */
    parameters[28] = 8; /* bits per sample */
}

static void build_linear_lut(uint8_t lut[RICOH_LUT_SIZE])
{
    for (size_t channel = 0; channel < 3; channel++) {
        for (size_t sample = 0; sample < 1024; sample++) {
            lut[channel * 1024 + sample] = (uint8_t)(sample / 4);
        }
    }
}

int ricoh_send_scan_setup(
    const RicohTransport *transport,
    int dpi,
    RicohScanMode mode
)
{
    uint8_t parameters[RICOH_PARAMETER_SIZE];
    uint8_t lut_command[RICOH_LUT_COMMAND_SIZE] = {
        RICOH_OP_SET_LUT, 0, 0, 0, 0, 4
    };
    uint8_t lut[RICOH_LUT_SIZE];

    if (!transport || !transport->write) return -1;
    if (dpi != 300 && dpi != 600) return -1;
    if (mode != RICOH_SCAN_GRAY && mode != RICOH_SCAN_COLOR) return -1;

    build_parameters(parameters, dpi, mode);
    build_linear_lut(lut);

    if (write_opcode(transport, RICOH_OP_SET_PARAMETER)) return -1;
    if (write_all(transport, parameters, sizeof(parameters))) return -1;
    if (write_all(transport, lut_command, sizeof(lut_command))) return -1;
    if (write_all(transport, lut, sizeof(lut))) return -1;
    return 0;
}

int ricoh_send_start(const RicohTransport *transport)
{
    if (!transport || !transport->write) return -1;
    return write_opcode(transport, RICOH_OP_START_SCAN);
}

int ricoh_send_stop(const RicohTransport *transport)
{
    if (!transport || !transport->write) return -1;
    return write_opcode(transport, RICOH_OP_STOP_SCAN);
}

size_t ricoh_next_read_size(
    size_t expected,
    size_t received,
    size_t transfer_capacity
)
{
    return received < expected ? transfer_capacity : 0;
}

size_t ricoh_drain_input(
    const RicohTransport *transport,
    uint8_t *buffer,
    size_t capacity,
    size_t max_reads,
    int timeout_ms
)
{
    size_t total = 0;

    if (!transport || !transport->read || !buffer || capacity == 0) return 0;
    for (size_t i = 0; i < max_reads; i++) {
        int received = transport->read(
            transport->context,
            buffer,
            capacity,
            timeout_ms
        );
        if (received <= 0) break;
        total += (size_t)received;
    }
    return total;
}

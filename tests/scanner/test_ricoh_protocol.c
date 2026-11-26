#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ricoh_protocol.h"
#include "ricoh_scanner.h"

typedef struct {
    uint8_t writes[4][RICOH_LUT_SIZE];
    size_t lengths[4];
    size_t write_count;
    size_t read_count;
} Capture;

static int capture_write(void *context, const uint8_t *data, size_t length)
{
    Capture *capture = context;
    assert(capture->write_count < 4);
    assert(length <= sizeof(capture->writes[0]));
    memcpy(capture->writes[capture->write_count], data, length);
    capture->lengths[capture->write_count] = length;
    capture->write_count++;
    return (int)length;
}

static int capture_read(void *context, uint8_t *data, size_t length, int timeout_ms)
{
    Capture *capture = context;
    (void)data;
    (void)length;
    (void)timeout_ms;
    capture->read_count++;
    return 0;
}

static uint32_t read_le32(const uint8_t *data)
{
    return (uint32_t)data[0] |
           ((uint32_t)data[1] << 8) |
           ((uint32_t)data[2] << 16) |
           ((uint32_t)data[3] << 24);
}

static void test_setup_matches_windows_driver_wire_sequence(void)
{
    Capture capture = {0};
    RicohTransport transport = {
        .context = &capture,
        .write = capture_write,
        .read = capture_read,
    };

    assert(ricoh_send_scan_setup(&transport, 300, RICOH_SCAN_GRAY) == 0);

    assert(capture.write_count == 4);
    assert(capture.read_count == 0);

    assert(capture.lengths[0] == 4);
    assert(read_le32(capture.writes[0]) == RICOH_OP_SET_PARAMETER);

    assert(capture.lengths[1] == RICOH_PARAMETER_SIZE);
    assert(capture.writes[1][0] == 0); /* flatbed */
    assert(capture.writes[1][1] == 1); /* one byte per pixel */
    assert(capture.writes[1][2] == 1); /* grayscale */
    assert(read_le32(&capture.writes[1][4]) == 300);
    assert(read_le32(&capture.writes[1][8]) == 300);
    assert(read_le32(&capture.writes[1][12]) == 2550);
    assert(read_le32(&capture.writes[1][16]) == 3508);
    assert(read_le32(&capture.writes[1][20]) == 0);
    assert(read_le32(&capture.writes[1][24]) == 0);
    assert(capture.writes[1][28] == 8);

    assert(capture.lengths[2] == RICOH_LUT_COMMAND_SIZE);
    assert(memcmp(capture.writes[2],
                  (uint8_t[]){RICOH_OP_SET_LUT, 0, 0, 0, 0, 4},
                  RICOH_LUT_COMMAND_SIZE) == 0);

    assert(capture.lengths[3] == RICOH_LUT_SIZE);
    for (size_t channel = 0; channel < 3; channel++) {
        for (size_t i = 0; i < 1024; i++) {
            assert(capture.writes[3][channel * 1024 + i] == i / 4);
        }
    }
}

static void test_start_is_write_only(void)
{
    Capture capture = {0};
    RicohTransport transport = {
        .context = &capture,
        .write = capture_write,
        .read = capture_read,
    };

    assert(ricoh_send_start(&transport) == 0);
    assert(capture.write_count == 1);
    assert(capture.read_count == 0);
    assert(capture.lengths[0] == 4);
    assert(read_le32(capture.writes[0]) == RICOH_OP_START_SCAN);
}

static void test_color_setup_uses_rgb_mode_with_one_raw_byte_unit(void)
{
    Capture capture = {0};
    RicohTransport transport = {
        .context = &capture,
        .write = capture_write,
        .read = capture_read,
    };

    assert(ricoh_send_scan_setup(&transport, 600, RICOH_SCAN_COLOR) == 0);
    assert(capture.write_count == 4);
    assert(capture.read_count == 0);
    assert(capture.writes[1][0] == 0); /* flatbed */
    assert(capture.writes[1][1] == 1); /* fixed RtScan raw byte unit */
    assert(capture.writes[1][2] == 2); /* interleaved RGB */
    assert(read_le32(&capture.writes[1][4]) == 600);
    assert(read_le32(&capture.writes[1][8]) == 600);
    assert(read_le32(&capture.writes[1][12]) == 5100);
    assert(read_le32(&capture.writes[1][16]) == 7016);
    assert(capture.writes[1][28] == 8);
}

static void test_final_usb_read_keeps_full_transfer_capacity(void)
{
    assert(ricoh_next_read_size(8945400, 8901376, 65536) == 65536);
    assert(ricoh_next_read_size(8945400, 8945400, 65536) == 0);
}

typedef struct {
    int results[3];
    size_t index;
} ReadScript;

static int scripted_read(void *context, uint8_t *data, size_t length, int timeout_ms)
{
    ReadScript *script = context;
    (void)data;
    (void)length;
    (void)timeout_ms;
    return script->results[script->index++];
}

static void test_drain_reads_until_input_is_empty(void)
{
    ReadScript script = {
        .results = {65536, 44024, 0},
    };
    RicohTransport transport = {
        .context = &script,
        .read = scripted_read,
    };
    uint8_t buffer[65536];

    assert(ricoh_drain_input(&transport, buffer, sizeof(buffer), 8, 250) == 109560);
    assert(script.index == 3);
}

static void test_get_parameter_block_is_nine_little_endian_fields(void)
{
    uint8_t block[RICOH_GET_PARAMETER_SIZE] = {
        0x34, 0x21, 0x00, 0x00,
        0xB4, 0x2D, 0x00, 0x00,
        0x2C, 0x01, 0x00, 0x00,
        0x2C, 0x01, 0x00, 0x00,
        0x01, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x88, 0x00,
        0xF8, 0x09, 0x00, 0x00,
        0x2C, 0x01, 0x00, 0x00,
        0x2C, 0x01, 0x00, 0x00
    };
    RicohScanCapabilities capabilities;

    assert(ricoh_parse_get_parameter(block, sizeof(block), &capabilities));
    assert(capabilities.present);
    assert(capabilities.max_width_mils == 8500);
    assert(capabilities.max_height_mils == 11700);
    assert(capabilities.x_resolution == 300);
    assert(capabilities.y_resolution == 300);
    assert(capabilities.mode == 1);
    assert(capabilities.bytes_per_line == 2552);
    assert(!ricoh_parse_get_parameter(block, 35, &capabilities));
}

int main(void)
{
    test_setup_matches_windows_driver_wire_sequence();
    test_start_is_write_only();
    test_color_setup_uses_rgb_mode_with_one_raw_byte_unit();
    test_final_usb_read_keeps_full_transfer_capacity();
    test_drain_reads_until_input_is_empty();
    test_get_parameter_block_is_nine_little_endian_fields();
    puts("ricoh protocol tests passed");
    return 0;
}

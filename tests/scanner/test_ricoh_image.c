#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ricoh_image.h"

static void test_unmirror_reverses_each_row_independently(void)
{
    uint8_t image[] = {
        1, 2, 3,
        4, 5, 6,
    };
    const uint8_t expected[] = {
        3, 2, 1,
        6, 5, 4,
    };

    ricoh_unmirror_gray_image(image, 3, 2);

    assert(memcmp(image, expected, sizeof(image)) == 0);
}

static void test_decode_drops_padding_and_rotates_sensor_image(void)
{
    uint8_t image[] = {
        1, 2, 3, 90, 91,
        4, 5, 6, 92, 93,
    };
    const uint8_t expected[] = {
        6, 5, 4,
        3, 2, 1,
    };

    size_t output_size = ricoh_decode_gray_in_place(image, 5, 3, 2);

    assert(output_size == sizeof(expected));
    assert(memcmp(image, expected, sizeof(expected)) == 0);
}

static void test_hardware_stride_includes_two_padding_bytes_at_300_dpi(void)
{
    assert(ricoh_gray_raw_stride(300) == 2552);
    assert(ricoh_gray_raw_stride(600) == 5100);
}

static void test_color_strides_match_captured_hardware_streams(void)
{
    assert(ricoh_color_raw_stride(300) == 7652);
    assert(ricoh_color_raw_stride(600) == 15300);
}

static void test_color_decode_drops_padding_and_rotates_pixels_not_channels(void)
{
    uint8_t image[] = {
        1, 2, 3, 4, 5, 6, 90, 91,
        7, 8, 9, 10, 11, 12, 92, 93,
    };
    const uint8_t expected[] = {
        10, 11, 12, 7, 8, 9,
        4, 5, 6, 1, 2, 3,
    };

    size_t output_size = ricoh_decode_color_in_place(image, 8, 2, 2);

    assert(output_size == sizeof(expected));
    assert(memcmp(image, expected, sizeof(expected)) == 0);
}

int main(void)
{
    test_unmirror_reverses_each_row_independently();
    test_decode_drops_padding_and_rotates_sensor_image();
    test_hardware_stride_includes_two_padding_bytes_at_300_dpi();
    test_color_strides_match_captured_hardware_streams();
    test_color_decode_drops_padding_and_rotates_pixels_not_channels();
    puts("ricoh image tests passed");
    return 0;
}

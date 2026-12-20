#include "ricoh_image.h"

#include <string.h>

size_t ricoh_gray_raw_stride(int dpi)
{
    return dpi == 600 ? 5100 : 2552;
}

size_t ricoh_color_raw_stride(int dpi)
{
    return dpi == 600 ? 15300 : 7652;
}

void ricoh_unmirror_gray_image(uint8_t *image, size_t width, size_t height)
{
    if (!image || width == 0) return;

    for (size_t y = 0; y < height; y++) {
        uint8_t *row = image + y * width;
        for (size_t left = 0, right = width - 1; left < right; left++, right--) {
            uint8_t value = row[left];
            row[left] = row[right];
            row[right] = value;
        }
    }
}

size_t ricoh_decode_gray_in_place(
    uint8_t *image,
    size_t raw_stride,
    size_t pixel_width,
    size_t height
)
{
    if (!image || pixel_width == 0 || raw_stride < pixel_width) return 0;
    if (height > SIZE_MAX / pixel_width) return 0;

    for (size_t y = 0; y < height; y++) {
        uint8_t *destination = image + y * pixel_width;
        const uint8_t *source = image + y * raw_stride;
        memmove(destination, source, pixel_width);
    }
    size_t output_size = pixel_width * height;
    for (size_t left = 0, right = output_size - 1;
         left < right;
         left++, right--) {
        uint8_t value = image[left];
        image[left] = image[right];
        image[right] = value;
    }
    return output_size;
}

size_t ricoh_decode_color_in_place(
    uint8_t *image,
    size_t raw_stride,
    size_t pixel_width,
    size_t height
)
{
    if (!image || pixel_width == 0 || height == 0 || pixel_width > SIZE_MAX / 3) return 0;
    const size_t row_size = pixel_width * 3;
    if (raw_stride < row_size || height > SIZE_MAX / row_size) return 0;

    for (size_t y = 0; y < height; y++) {
        uint8_t *destination = image + y * row_size;
        const uint8_t *source = image + y * raw_stride;
        memmove(destination, source, row_size);
    }

    const size_t pixel_count = pixel_width * height;
    for (size_t left = 0, right = pixel_count - 1;
         left < right;
         left++, right--) {
        uint8_t *left_pixel = image + left * 3;
        uint8_t *right_pixel = image + right * 3;
        for (size_t channel = 0; channel < 3; channel++) {
            uint8_t value = left_pixel[channel];
            left_pixel[channel] = right_pixel[channel];
            right_pixel[channel] = value;
        }
    }
    return pixel_count * 3;
}

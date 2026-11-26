#ifndef RICOH_IMAGE_H
#define RICOH_IMAGE_H

#include <stddef.h>
#include <stdint.h>

size_t ricoh_gray_raw_stride(int dpi);
size_t ricoh_color_raw_stride(int dpi);
void ricoh_unmirror_gray_image(uint8_t *image, size_t width, size_t height);
size_t ricoh_decode_gray_in_place(
    uint8_t *image,
    size_t raw_stride,
    size_t pixel_width,
    size_t height
);
size_t ricoh_decode_color_in_place(
    uint8_t *image,
    size_t raw_stride,
    size_t pixel_width,
    size_t height
);

#endif

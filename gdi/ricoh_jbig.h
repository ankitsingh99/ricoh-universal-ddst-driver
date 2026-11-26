#ifndef RICOH_JBIG_H
#define RICOH_JBIG_H

#include <stddef.h>
#include <stdint.h>

enum {
    RICOH_JBIG_ORDER = 0x03,
    /* Official SP 210 BIH: LRLTWO enabled, TPBON disabled. */
    RICOH_JBIG_OPTIONS = 0x40,
    RICOH_JBIG_STRIPE_LINES = 256,
};

int ricoh_jbig_compress(const uint8_t *bitmap, uint32_t width_bits,
                        uint32_t line_count, size_t stride,
                        uint8_t **output, size_t *output_size);
int ricoh_jbig_decompress(const uint8_t *compressed, size_t compressed_size,
                          uint8_t *bitmap, size_t bitmap_size,
                          uint32_t expected_width, uint32_t expected_height);

#endif

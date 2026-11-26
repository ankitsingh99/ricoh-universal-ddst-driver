#include "ricoh_jbig.h"

#include <jbig.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t *data;
    size_t size;
    size_t capacity;
    int failed;
} ricoh_jbig_buffer;

static void append_encoded(unsigned char *data, size_t size, void *opaque)
{
    ricoh_jbig_buffer *buffer = opaque;
    size_t capacity;
    uint8_t *resized;

    if (buffer->failed || size > SIZE_MAX - buffer->size) {
        buffer->failed = 1;
        return;
    }
    if (buffer->size + size > buffer->capacity) {
        capacity = buffer->capacity ? buffer->capacity : 256;
        while (capacity < buffer->size + size) {
            if (capacity > SIZE_MAX / 2) {
                buffer->failed = 1;
                return;
            }
            capacity *= 2;
        }
        resized = realloc(buffer->data, capacity);
        if (!resized) {
            buffer->failed = 1;
            return;
        }
        buffer->data = resized;
        buffer->capacity = capacity;
    }
    memcpy(buffer->data + buffer->size, data, size);
    buffer->size += size;
}

int ricoh_jbig_compress(const uint8_t *bitmap, uint32_t width_bits,
                        uint32_t line_count, size_t stride,
                        uint8_t **output, size_t *output_size)
{
    struct jbg_enc_state encoder;
    unsigned char *planes[1];
    ricoh_jbig_buffer buffer = { 0 };
    size_t padded_size;
    uint8_t *padded;

    if (!bitmap || !output || !output_size || width_bits == 0 ||
        (width_bits & 7u) != 0 || line_count == 0 ||
        line_count > RICOH_JBIG_STRIPE_LINES ||
        stride < width_bits / 8u)
        return 0;

    *output = NULL;
    *output_size = 0;
    planes[0] = (unsigned char *)(uintptr_t)bitmap;
    jbg_enc_init(&encoder, width_bits, line_count, 1, planes,
                 append_encoded, &buffer);
    jbg_enc_options(&encoder, RICOH_JBIG_ORDER, RICOH_JBIG_OPTIONS,
                    RICOH_JBIG_STRIPE_LINES, 0, 0);
    jbg_enc_out(&encoder);
    jbg_enc_free(&encoder);
    if (buffer.failed || buffer.size < 20) {
        free(buffer.data);
        return 0;
    }

    padded_size = 20 + ((buffer.size - 20 + 31) / 32) * 32;
    padded = realloc(buffer.data, padded_size);
    if (!padded) {
        free(buffer.data);
        return 0;
    }
    memset(padded + buffer.size, 0, padded_size - buffer.size);
    *output = padded;
    *output_size = padded_size;
    return 1;
}

int ricoh_jbig_decompress(const uint8_t *compressed, size_t compressed_size,
                          uint8_t *bitmap, size_t bitmap_size,
                          uint32_t expected_width, uint32_t expected_height)
{
    struct jbg_dec_state decoder;
    size_t consumed = 0;
    unsigned long decoded_size;
    int status;

    if (!compressed || compressed_size < 20 || !bitmap ||
        expected_width == 0 || expected_height == 0)
        return 0;

    jbg_dec_init(&decoder);
    status = jbg_dec_in(&decoder, (unsigned char *)(uintptr_t)compressed,
                        compressed_size, &consumed);
    if (status != JBG_EOK ||
        jbg_dec_getwidth(&decoder) != expected_width ||
        jbg_dec_getheight(&decoder) != expected_height) {
        jbg_dec_free(&decoder);
        return 0;
    }
    decoded_size = jbg_dec_getsize(&decoder);
    if (decoded_size > bitmap_size) {
        jbg_dec_free(&decoder);
        return 0;
    }
    memcpy(bitmap, jbg_dec_getimage(&decoder, 0), decoded_size);
    jbg_dec_free(&decoder);
    return 1;
}

#include "ricoh_jbig.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void test_known_zero_fixture(void)
{
    static const uint8_t expected[] = {
        0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x80,
        0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x01, 0x00,
        0x00, 0x00, 0x03, 0x40, 0x4c, 0xff, 0x02,
    };
    uint8_t bitmap[16] = { 0 };
    uint8_t *compressed = NULL;
    size_t compressed_size = 0;

    assert(RICOH_JBIG_ORDER == 0x03);
    assert(RICOH_JBIG_OPTIONS == 0x40);
    assert(ricoh_jbig_compress(bitmap, 128, 1, sizeof(bitmap),
                               &compressed, &compressed_size));
    /* Captured from the official rastertolilo for this exact raster. */
    assert(compressed[18] == 0x03);
    assert(compressed[19] == 0x40);
    assert(compressed_size == 52);
    assert(memcmp(compressed, expected, sizeof(expected)) == 0);
    for (size_t i = sizeof(expected); i < compressed_size; ++i)
        assert(compressed[i] == 0);
    assert((compressed_size - 20) % 32 == 0);
    free(compressed);
}

static void test_round_trip(void)
{
    enum { WIDTH = 256, HEIGHT = 17, STRIDE = WIDTH / 8 };
    uint8_t bitmap[STRIDE * HEIGHT];
    uint8_t decoded[sizeof(bitmap)];
    uint8_t *compressed = NULL;
    size_t compressed_size = 0;

    for (size_t i = 0; i < sizeof(bitmap); ++i)
        bitmap[i] = (uint8_t)(i * 37u + 11u);

    assert(ricoh_jbig_compress(bitmap, WIDTH, HEIGHT, STRIDE,
                               &compressed, &compressed_size));
    memset(decoded, 0, sizeof(decoded));
    assert(ricoh_jbig_decompress(compressed, compressed_size,
                                 decoded, sizeof(decoded), WIDTH, HEIGHT));
    assert(memcmp(decoded, bitmap, sizeof(bitmap)) == 0);
    free(compressed);
}

static void test_malformed_inputs(void)
{
    uint8_t bitmap[32] = { 0 };
    uint8_t *compressed = NULL;
    size_t compressed_size = 0;

    assert(!ricoh_jbig_compress(NULL, 128, 1, 16,
                                &compressed, &compressed_size));
    assert(!ricoh_jbig_compress(bitmap, 127, 1, 16,
                                &compressed, &compressed_size));
    assert(!ricoh_jbig_compress(bitmap, 256, 1, 16,
                                &compressed, &compressed_size));
    assert(!ricoh_jbig_compress(bitmap, 128, 257, 16,
                                &compressed, &compressed_size));
    assert(!ricoh_jbig_decompress(bitmap, sizeof(bitmap), bitmap,
                                  sizeof(bitmap), 128, 1));
}

int main(void)
{
    test_known_zero_fixture();
    test_round_trip();
    test_malformed_inputs();
    puts("ricoh_jbig tests passed");
    return 0;
}

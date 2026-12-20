#ifndef RICOH_RASTER_H
#define RICOH_RASTER_H

#include "ricoh_error.h"
#include <stddef.h>
#include <stdint.h>

typedef enum {
    RICOH_CS_UNKNOWN = 0,
    RICOH_CS_MONO_K,
    RICOH_CS_MONO_W,
    RICOH_CS_GRAY_8,
    RICOH_CS_RGB_24,
    RICOH_CS_RGBA_32
} ricoh_colorspace_t;

typedef enum {
    RICOH_ORIENT_PORTRAIT = 0,
    RICOH_ORIENT_LANDSCAPE,
    RICOH_ORIENT_REVERSE_PORTRAIT,
    RICOH_ORIENT_REVERSE_LANDSCAPE
} ricoh_orientation_t;

/*
 * Protocol-neutral normalized page raster contract (Section 4.1).
 * Buffer ownership is explicit: owns_data=1 means caller transfers ownership
 * to ricoh_raster_free(); owns_data=0 means borrowed non-owning view.
 */
typedef struct {
    uint32_t width;
    uint32_t height;
    uint32_t dpi_x;
    uint32_t dpi_y;
    ricoh_colorspace_t colorspace;
    uint16_t bpp;
    size_t bytes_per_line;
    uint32_t page_number;
    ricoh_orientation_t orientation;
    uint32_t margin_left_px;
    uint32_t margin_top_px;
    uint32_t margin_right_px;
    uint32_t margin_bottom_px;
    int compressed;
    uint8_t *data;
    size_t data_len;
    int owns_data;
} ricoh_raster_page_t;

/* Reject absurd dimensions (default ceiling: 1200 DPI A3+) */
#define RICOH_MAX_RASTER_DIM 32768U
#define RICOH_MAX_RASTER_BYTES (256UL * 1024UL * 1024UL)

ricoh_error_code_t ricoh_raster_validate(const ricoh_raster_page_t *page);
ricoh_error_code_t ricoh_raster_alloc(ricoh_raster_page_t *page,
                                      uint32_t width, uint32_t height,
                                      uint32_t dpi_x, uint32_t dpi_y,
                                      ricoh_colorspace_t cs);
void ricoh_raster_free(ricoh_raster_page_t *page);

#endif /* RICOH_RASTER_H */

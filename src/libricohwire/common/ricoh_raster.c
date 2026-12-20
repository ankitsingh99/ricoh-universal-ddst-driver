#include "ricoh_raster.h"
#include "ricohwire.h"

#include <stdlib.h>
#include <string.h>

static uint16_t bpp_for_cs(ricoh_colorspace_t cs)
{
    switch (cs) {
    case RICOH_CS_MONO_K:
    case RICOH_CS_MONO_W:  return 1;
    case RICOH_CS_GRAY_8:  return 8;
    case RICOH_CS_RGB_24:  return 24;
    case RICOH_CS_RGBA_32: return 32;
    default:               return 0;
    }
}

ricoh_error_code_t ricoh_raster_validate(const ricoh_raster_page_t *page)
{
    size_t min_stride = 0;
    size_t required = 0;

    if (!page)
        return RICOH_ERR_INVALID_ARG;
    if (page->width == 0 || page->height == 0 ||
        page->width > RICOH_MAX_RASTER_DIM || page->height > RICOH_MAX_RASTER_DIM)
        return RICOH_ERR_INVALID_RASTER;
    if (page->dpi_x == 0 || page->dpi_y == 0)
        return RICOH_ERR_INVALID_RASTER;

    uint16_t expected_bpp = bpp_for_cs(page->colorspace);
    if (expected_bpp == 0 || page->bpp != expected_bpp)
        return RICOH_ERR_INVALID_RASTER;

    if (page->bpp == 1) {
        size_t padded = 0;
        if (!ricoh_checked_add_size((size_t)page->width, 7u, &padded))
            return RICOH_ERR_OVERFLOW;
        min_stride = padded / 8u;
    } else {
        if (!ricoh_checked_mul_size((size_t)page->width, (size_t)(page->bpp / 8u), &min_stride))
            return RICOH_ERR_OVERFLOW;
    }

    if (page->bytes_per_line < min_stride)
        return RICOH_ERR_INVALID_RASTER;
    if (!ricoh_checked_mul_size(page->bytes_per_line, (size_t)page->height, &required))
        return RICOH_ERR_OVERFLOW;
    if (required > RICOH_MAX_RASTER_BYTES)
        return RICOH_ERR_OVERFLOW;

    if (!page->compressed) {
        if (!page->data || page->data_len < required)
            return RICOH_ERR_INVALID_RASTER;
    } else if (!page->data && page->data_len > 0) {
        return RICOH_ERR_INVALID_RASTER;
    }
    return RICOH_ERR_OK;
}

ricoh_error_code_t ricoh_raster_alloc(ricoh_raster_page_t *page,
                                      uint32_t width, uint32_t height,
                                      uint32_t dpi_x, uint32_t dpi_y,
                                      ricoh_colorspace_t cs)
{
    size_t stride = 0;
    size_t total = 0;
    uint16_t bpp = bpp_for_cs(cs);

    if (!page || width == 0 || height == 0 || dpi_x == 0 || dpi_y == 0 || bpp == 0)
        return RICOH_ERR_INVALID_ARG;
    if (width > RICOH_MAX_RASTER_DIM || height > RICOH_MAX_RASTER_DIM)
        return RICOH_ERR_INVALID_RASTER;

    if (bpp == 1) {
        size_t padded = 0;
        if (!ricoh_checked_add_size((size_t)width, 7u, &padded))
            return RICOH_ERR_OVERFLOW;
        stride = padded / 8u;
    } else {
        if (!ricoh_checked_mul_size((size_t)width, (size_t)(bpp / 8u), &stride))
            return RICOH_ERR_OVERFLOW;
    }

    if (!ricoh_checked_mul_size(stride, (size_t)height, &total) || total > RICOH_MAX_RASTER_BYTES)
        return RICOH_ERR_OVERFLOW;

    memset(page, 0, sizeof(*page));
    page->data = (uint8_t *)calloc(1, total);
    if (!page->data)
        return RICOH_ERR_OUT_OF_MEMORY;

    page->width = width;
    page->height = height;
    page->dpi_x = dpi_x;
    page->dpi_y = dpi_y;
    page->colorspace = cs;
    page->bpp = bpp;
    page->bytes_per_line = stride;
    page->data_len = total;
    page->owns_data = 1;
    return RICOH_ERR_OK;
}

void ricoh_raster_free(ricoh_raster_page_t *page)
{
    if (!page) return;
    if (page->owns_data && page->data) {
        free(page->data);
    }
    memset(page, 0, sizeof(*page));
}

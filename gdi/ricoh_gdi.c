#include "ricoh_gdi.h"

#include <string.h>

const uint8_t ricoh_gdi_job_end[4] = { 'J', 'I', 'D', 'G' };
const uint8_t ricoh_gdi_cancel[16] = {
    'G', 'D', 'I', 'C', ' ', 'C', 'A', 'N',
    'C', 'E', 'L', ' ', ' ', ' ', ' ', ' '
};

static void put_be16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)(value >> 8);
    p[1] = (uint8_t)value;
}

static void put_be32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)(value >> 24);
    p[1] = (uint8_t)(value >> 16);
    p[2] = (uint8_t)(value >> 8);
    p[3] = (uint8_t)value;
}

uint16_t ricoh_gdi_align_width(uint32_t width)
{
    uint32_t aligned;

    if (width == 0 || width > 65535)
        return 0;
    aligned = (width + 127u) & ~127u;
    return aligned <= 65535 ? (uint16_t)aligned : 0;
}

uint16_t ricoh_gdi_band_count(uint32_t height)
{
    uint32_t count;

    if (height == 0 || height > 65535)
        return 0;
    count = (height + RICOH_GDI_BAND_LINES - 1) / RICOH_GDI_BAND_LINES;
    return count <= 65535 ? (uint16_t)count : 0;
}

int ricoh_gdi_make_job(uint8_t out[RICOH_GDI_JOB_SIZE],
                       const ricoh_gdi_job_params *p)
{
    size_t title_len;

    if (!out || !p || p->copies == 0 || !p->title)
        return 0;

    memset(out, 0, RICOH_GDI_JOB_SIZE);
    memcpy(out, "GDIJ", 4);
    put_be32(out + 4, RICOH_GDI_JOB_SIZE);
    put_be16(out + 8, 100);
    put_be16(out + 10, p->copies);
    out[12] = p->toner_save != 0;
    out[13] = p->edge_smoothing != 0;
    put_be16(out + 16, p->collate ? 8 : 0);
    put_be16(out + 18, RICOH_GDI_SETUP_SIZE);
    put_be16(out + 32, RICOH_GDI_BAND_LINES);
    put_be16(out + 34, 2);
    title_len = strlen(p->title);
    if (title_len > RICOH_GDI_JOB_SIZE - 57)
        title_len = RICOH_GDI_JOB_SIZE - 57;
    memcpy(out + 56, p->title, title_len);
    return 1;
}

void ricoh_gdi_make_setup(uint8_t out[RICOH_GDI_SETUP_SIZE])
{
    memset(out, 0, RICOH_GDI_SETUP_SIZE);
    memcpy(out, "GJET", 4);
    put_be32(out + 4, RICOH_GDI_SETUP_SIZE);
}

int ricoh_gdi_make_page(uint8_t out[RICOH_GDI_PAGE_SIZE],
                        const ricoh_gdi_page_params *p)
{
    if (!out || !p || p->width_pixels == 0 || p->height_pixels == 0 ||
        p->band_count == 0)
        return 0;

    memset(out, 0, RICOH_GDI_PAGE_SIZE);
    memcpy(out, "GDIP", 4);
    put_be32(out + 4, RICOH_GDI_PAGE_SIZE);
    out[8] = p->paper;
    out[9] = p->tray;
    out[10] = p->media;
    put_be16(out + 12, p->width_pixels);
    put_be16(out + 14, p->height_pixels);
    for (size_t off = 16; off < 24; off += 2)
        put_be16(out + off, p->vertical_margin_pixels);
    for (size_t off = 24; off < 32; off += 2)
        put_be16(out + off, p->horizontal_margin_pixels);
    out[32] = 1;
    out[33] = (uint8_t)(1 | (p->blank ? 0x20 : 0));
    put_be16(out + 34, p->page_number);
    put_be16(out + 54, p->band_count);
    put_be32(out + 56, p->paper_width_um);
    put_be32(out + 60, p->paper_height_um);
    return 1;
}

int ricoh_gdi_make_band(uint8_t out[RICOH_GDI_BAND_SIZE],
                        const ricoh_gdi_band_params *p)
{
    uint32_t flags = 0;

    if (!out || !p || p->band_count == 0 || p->band_index >= p->band_count ||
        p->width_pixels == 0 || p->line_count == 0 ||
        p->line_count > RICOH_GDI_BAND_LINES)
        return 0;

    if (p->band_index == 0)
        flags |= RICOH_GDI_BAND_FIRST;
    if (p->band_index + 1 == p->band_count)
        flags |= RICOH_GDI_BAND_LAST;

    memset(out, 0, RICOH_GDI_BAND_SIZE);
    memcpy(out, "GDIB", 4);
    put_be32(out + 4, flags);
    put_be32(out + 8, p->payload_size);
    put_be16(out + 24, p->width_pixels);
    put_be16(out + 26, p->line_count);
    return 1;
}

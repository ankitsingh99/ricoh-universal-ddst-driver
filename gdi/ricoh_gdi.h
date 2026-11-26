#ifndef RICOH_GDI_H
#define RICOH_GDI_H

#include <stddef.h>
#include <stdint.h>

enum {
    RICOH_GDI_JOB_SIZE = 120,
    RICOH_GDI_SETUP_SIZE = 168,
    RICOH_GDI_PAGE_SIZE = 64,
    RICOH_GDI_BAND_SIZE = 32,
    RICOH_GDI_BAND_LINES = 256,
    RICOH_GDI_BAND_FIRST = 1,
    RICOH_GDI_BAND_LAST = 2,
};

typedef enum {
    RICOH_PAPER_LETTER = 1,
    RICOH_PAPER_LEGAL = 5,
    RICOH_PAPER_EXECUTIVE = 7,
    RICOH_PAPER_A4 = 9,
    RICOH_PAPER_A5 = 11,
    RICOH_PAPER_B5 = 13,
    RICOH_PAPER_A6 = 70,
    RICOH_PAPER_B6 = 88,
    RICOH_PAPER_HALF_LETTER = 6,
    RICOH_PAPER_16K = 119,
    RICOH_PAPER_16K1 = 120,
    RICOH_PAPER_16K2 = 121,
    RICOH_PAPER_CUSTOM = 255,
} ricoh_gdi_paper;

typedef enum {
    RICOH_TRAY_AUTO = 0,
    RICOH_TRAY_MANUAL = 1,
    RICOH_TRAY_1 = 2,
} ricoh_gdi_tray;

typedef enum {
    RICOH_MEDIA_PLAIN_RECYCLED = 0,
    RICOH_MEDIA_PLAIN = 1,
    RICOH_MEDIA_RECYCLED = 2,
    RICOH_MEDIA_THICK = 12,
    RICOH_MEDIA_THIN = 13,
} ricoh_gdi_media;

typedef struct {
    uint16_t copies;
    int toner_save;
    int edge_smoothing;
    int collate;
    const char *title;
} ricoh_gdi_job_params;

typedef struct {
    uint8_t paper;
    uint8_t tray;
    uint8_t media;
    uint16_t width_pixels;
    uint16_t height_pixels;
    uint16_t vertical_margin_pixels;
    uint16_t horizontal_margin_pixels;
    uint16_t page_number;
    uint16_t band_count;
    uint32_t paper_width_um;
    uint32_t paper_height_um;
    int blank;
} ricoh_gdi_page_params;

typedef struct {
    uint32_t payload_size;
    uint16_t width_pixels;
    uint16_t line_count;
    uint32_t band_index;
    uint32_t band_count;
} ricoh_gdi_band_params;

extern const uint8_t ricoh_gdi_job_end[4];
extern const uint8_t ricoh_gdi_cancel[16];

int ricoh_gdi_make_job(uint8_t out[RICOH_GDI_JOB_SIZE],
                       const ricoh_gdi_job_params *params);
void ricoh_gdi_make_setup(uint8_t out[RICOH_GDI_SETUP_SIZE]);
int ricoh_gdi_make_page(uint8_t out[RICOH_GDI_PAGE_SIZE],
                        const ricoh_gdi_page_params *params);
int ricoh_gdi_make_band(uint8_t out[RICOH_GDI_BAND_SIZE],
                        const ricoh_gdi_band_params *params);

uint16_t ricoh_gdi_align_width(uint32_t width);
uint16_t ricoh_gdi_band_count(uint32_t height);

#endif

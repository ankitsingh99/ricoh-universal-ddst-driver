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
    /* SP C240SF merges a 2-line remainder into the last band (e.g. Letter: 258/256). */
    RICOH_C240_MAX_BAND_LINES = 258,
    RICOH_C240_BAND_REMAINDER_PAD = 2,
    RICOH_C240_GDIJ_DUPLEX_FLAG = 0x02,
    RICOH_C240_GDIP_DEFAULT_MARGIN = 0x0064,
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

/* SP C240SF diverges from SP 210SU media codes (e.g. Plain=15, Thin=18). */
typedef enum {
    RICOH_C240_MEDIA_DEFAULT = 0,
    RICOH_C240_MEDIA_MIDDLE_THICK = 1,
    RICOH_C240_MEDIA_RECYCLED = 2,
    RICOH_C240_MEDIA_COLOR = 3,
    RICOH_C240_MEDIA_LETTERHEAD = 4,
    RICOH_C240_MEDIA_PREPRINTED = 5,
    RICOH_C240_MEDIA_PREPUNCHED = 6,
    RICOH_C240_MEDIA_LABELS = 7,
    RICOH_C240_MEDIA_BOND = 8,
    RICOH_C240_MEDIA_CARDSTOCK = 9,
    RICOH_C240_MEDIA_THICK2 = 12,
    RICOH_C240_MEDIA_ENVELOPE = 14,
    RICOH_C240_MEDIA_PLAIN = 15,
    RICOH_C240_MEDIA_THICK1 = 16,
    RICOH_C240_MEDIA_THIN = 18,
} ricoh_c240_media;

typedef enum {
    RICOH_C240_GRADATION_SPEED = 0,
    RICOH_C240_GRADATION_STANDARD = 1,
    RICOH_C240_GRADATION_FINE = 3,
} ricoh_c240_gradation;

typedef enum {
    RICOH_C240_PAGE_SIMPLEX = 0x01,
    RICOH_C240_PAGE_FRONT = 0x05,
    RICOH_C240_PAGE_BACK = 0x0d,
    RICOH_C240_PAGE_BLANK_BACK = 0x2d,
} ricoh_c240_page_flags;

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

typedef struct {
    uint16_t copies;
    int economy_color;
    int duplex;
    int color;
    uint8_t gradation;
    uint8_t timestamp[4];
    const char *title;
} ricoh_c240_job_params;

typedef struct {
    uint8_t paper;
    uint8_t tray;
    uint8_t media;
    uint16_t width_pixels;
    uint16_t height_pixels;
    uint8_t page_flags;
    uint16_t page_number;
    uint16_t band_count;
    uint32_t paper_width_um;
    uint32_t paper_height_um;
} ricoh_c240_page_params;

typedef struct {
    uint32_t plane_lengths[4]; /* K, C, M, Y order */
    uint16_t width_pixels;
    uint16_t line_count;
    uint32_t band_index;
    uint32_t band_count;
} ricoh_c240_band_params;

extern const uint8_t ricoh_gdi_job_end[4];
extern const uint8_t ricoh_gdi_cancel[16];

int ricoh_gdi_make_job(uint8_t out[RICOH_GDI_JOB_SIZE],
                       const ricoh_gdi_job_params *params);
void ricoh_gdi_make_setup(uint8_t out[RICOH_GDI_SETUP_SIZE]);
int ricoh_gdi_make_page(uint8_t out[RICOH_GDI_PAGE_SIZE],
                        const ricoh_gdi_page_params *params);
int ricoh_gdi_make_band(uint8_t out[RICOH_GDI_BAND_SIZE],
                        const ricoh_gdi_band_params *params);

int ricoh_gdi_pack_timestamp(uint8_t out[4], int year, int month, int day,
                             int hour, int minute, int second);
int ricoh_c240_make_job(uint8_t out[RICOH_GDI_JOB_SIZE],
                        const ricoh_c240_job_params *params);
void ricoh_c240_make_setup(uint8_t out[RICOH_GDI_SETUP_SIZE],
                           int enable_k, int enable_c,
                           int enable_m, int enable_y);
int ricoh_c240_make_page(uint8_t out[RICOH_GDI_PAGE_SIZE],
                         const ricoh_c240_page_params *params);
int ricoh_c240_make_band_kcmy(uint8_t out[RICOH_GDI_BAND_SIZE],
                              const ricoh_c240_band_params *params);

uint16_t ricoh_gdi_align_width(uint32_t width);
uint16_t ricoh_gdi_band_count(uint32_t height);

#endif

#include "ricoh_gdi.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint16_t be16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | p[3];
}

static void test_job_records(void)
{
    uint8_t job[RICOH_GDI_JOB_SIZE];
    uint8_t setup[RICOH_GDI_SETUP_SIZE];
    ricoh_gdi_job_params p = {
        .copies = 2,
        .toner_save = 1,
        .edge_smoothing = 0,
        .collate = 1,
        .title = "fixture",
    };

    assert(ricoh_gdi_make_job(job, &p));
    assert(memcmp(job, "GDIJ", 4) == 0);
    assert(be32(job + 4) == RICOH_GDI_JOB_SIZE);
    assert(be16(job + 8) == 100);
    assert(be16(job + 10) == 2);
    assert(job[12] == 1);
    assert(job[13] == 0);
    assert(be16(job + 14) == 0);
    assert(be16(job + 16) == 8);
    assert(be16(job + 18) == RICOH_GDI_SETUP_SIZE);
    assert(be16(job + 32) == RICOH_GDI_BAND_LINES);
    assert(be16(job + 34) == 2);
    assert(memcmp(job + 56, "fixture", 7) == 0);
    assert(job[119] == 0);

    ricoh_gdi_make_setup(setup);
    assert(memcmp(setup, "GJET", 4) == 0);
    assert(be32(setup + 4) == RICOH_GDI_SETUP_SIZE);
    for (size_t i = 8; i < sizeof(setup); ++i)
        assert(setup[i] == 0);
}

static void test_official_option_mappings(void)
{
    assert(RICOH_PAPER_A4 == 9);
    assert(RICOH_PAPER_B5 == 13);
    assert(RICOH_PAPER_A5 == 11);
    assert(RICOH_PAPER_A6 == 70);
    assert(RICOH_PAPER_B6 == 88);
    assert(RICOH_PAPER_LEGAL == 5);
    assert(RICOH_PAPER_LETTER == 1);
    assert(RICOH_PAPER_EXECUTIVE == 7);
    assert(RICOH_PAPER_HALF_LETTER == 6);
    assert(RICOH_PAPER_16K == 119);
    assert(RICOH_PAPER_16K1 == 120);
    assert(RICOH_PAPER_16K2 == 121);
    assert(RICOH_TRAY_MANUAL == 1);
    assert(RICOH_TRAY_1 == 2);
    assert(RICOH_MEDIA_PLAIN_RECYCLED == 0);
    assert(RICOH_MEDIA_THIN == 13);
    assert(RICOH_MEDIA_PLAIN == 1);
    assert(RICOH_MEDIA_RECYCLED == 2);
    assert(RICOH_MEDIA_THICK == 12);
}

static void test_page_record_and_endian(void)
{
    uint8_t page[RICOH_GDI_PAGE_SIZE];
    ricoh_gdi_page_params p = {
        .paper = RICOH_PAPER_A4,
        .tray = RICOH_TRAY_1,
        .media = RICOH_MEDIA_THICK,
        .width_pixels = 0x1234,
        .height_pixels = 0x2345,
        .vertical_margin_pixels = 0x1111,
        .horizontal_margin_pixels = 0x2222,
        .page_number = 0x3456,
        .band_count = 0x0042,
        .paper_width_um = 210000,
        .paper_height_um = 297000,
    };

    assert(ricoh_gdi_make_page(page, &p));
    assert(memcmp(page, "GDIP", 4) == 0);
    assert(be32(page + 4) == RICOH_GDI_PAGE_SIZE);
    assert(page[8] == RICOH_PAPER_A4);
    assert(page[9] == RICOH_TRAY_1);
    assert(page[10] == RICOH_MEDIA_THICK);
    assert(page[11] == 0);
    assert(be16(page + 12) == 0x1234);
    assert(be16(page + 14) == 0x2345);
    for (size_t off = 16; off < 24; off += 2)
        assert(be16(page + off) == 0x1111);
    for (size_t off = 24; off < 32; off += 2)
        assert(be16(page + off) == 0x2222);
    assert(page[32] == 1);
    assert(page[33] == 1);
    assert(be16(page + 34) == 0x3456);
    for (size_t i = 36; i < 54; ++i)
        assert(page[i] == 0);
    assert(be16(page + 54) == 0x0042);
    assert(be32(page + 56) == 210000);
    assert(be32(page + 60) == 297000);

    p.blank = 1;
    assert(ricoh_gdi_make_page(page, &p));
    assert(page[33] == 0x21);

    assert(memcmp(ricoh_gdi_job_end, "JIDG", 4) == 0);
    assert(memcmp(ricoh_gdi_cancel, "GDIC CANCEL     ", 16) == 0);
}

static void test_band_flags(void)
{
    uint8_t band[RICOH_GDI_BAND_SIZE];
    ricoh_gdi_band_params p = {
        .payload_size = 0x01020304,
        .width_pixels = 0x1234,
        .line_count = RICOH_GDI_BAND_LINES,
    };

    p.band_index = 0;
    p.band_count = 3;
    assert(ricoh_gdi_make_band(band, &p));
    assert(memcmp(band, "GDIB", 4) == 0);
    assert(be32(band + 4) == RICOH_GDI_BAND_FIRST);
    assert(be32(band + 8) == 0x01020304);
    assert(be16(band + 24) == 0x1234);
    assert(be16(band + 26) == RICOH_GDI_BAND_LINES);

    p.band_index = 1;
    assert(ricoh_gdi_make_band(band, &p));
    assert(be32(band + 4) == 0);

    p.band_index = 2;
    p.line_count = 17;
    assert(ricoh_gdi_make_band(band, &p));
    assert(be32(band + 4) == RICOH_GDI_BAND_LAST);
    assert(be16(band + 26) == 17);

    p.band_index = 0;
    p.band_count = 1;
    assert(ricoh_gdi_make_band(band, &p));
    assert(be32(band + 4) ==
           (RICOH_GDI_BAND_FIRST | RICOH_GDI_BAND_LAST));
}

static void test_malformed_parameters(void)
{
    uint8_t out[RICOH_GDI_JOB_SIZE];
    ricoh_gdi_job_params job = { .copies = 0, .title = "bad" };
    ricoh_gdi_page_params page = {
        .width_pixels = 128,
        .height_pixels = 256,
        .vertical_margin_pixels = 100,
        .horizontal_margin_pixels = 200,
        .band_count = 1,
    };
    ricoh_gdi_band_params band = {
        .band_count = 1,
        .width_pixels = 128,
        .line_count = 256,
    };

    assert(!ricoh_gdi_make_job(out, &job));
    page.width_pixels = 0;
    assert(!ricoh_gdi_make_page(out, &page));
    page.width_pixels = 128;
    page.band_count = 0;
    assert(!ricoh_gdi_make_page(out, &page));
    band.line_count = 257;
    assert(!ricoh_gdi_make_band(out, &band));
    band.line_count = 256;
    band.band_index = 1;
    assert(!ricoh_gdi_make_band(out, &band));
}

int main(void)
{
    test_job_records();
    test_official_option_mappings();
    test_page_record_and_endian();
    test_band_flags();
    test_malformed_parameters();
    puts("ricoh_gdi tests passed");
    return 0;
}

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

static void test_c240_helpers(void)
{
    uint8_t ts[4];
    uint8_t job[RICOH_GDI_JOB_SIZE];
    uint8_t setup[RICOH_GDI_SETUP_SIZE];
    uint8_t page[RICOH_GDI_PAGE_SIZE];
    uint8_t band[RICOH_GDI_BAND_SIZE];

    /* Known capture vectors from Issue #10 */
    assert(ricoh_gdi_pack_timestamp(ts, 2026, 12, 24, 15, 40, 37));
    assert(ts[0] == 0xc6 && ts[1] == 0x2e && ts[2] == 0x95 && ts[3] == 0x0f);
    assert(ricoh_gdi_pack_timestamp(ts, 2026, 12, 23, 20, 38, 7));
    assert(ts[0] == 0xbe && ts[1] == 0x2e && ts[2] == 0x1c && ts[3] == 0xd4);
    assert(ricoh_gdi_pack_timestamp(ts, 2026, 12, 24, 12, 15, 20));
    assert(ts[0] == 0xc6 && ts[1] == 0x2e && ts[2] == 0x51 && ts[3] == 0xec);
    assert(!ricoh_gdi_pack_timestamp(ts, 1979, 12, 24, 0, 0, 0));
    assert(!ricoh_gdi_pack_timestamp(ts, 2026, 13, 1, 0, 0, 0));

    ricoh_c240_job_params jp = {
        .copies = 456,
        .economy_color = 1,
        .duplex = 1,
        .color = 1,
        .gradation = RICOH_C240_GRADATION_FINE,
        .timestamp = { 0xc6, 0x2e, 0x51, 0xec },
        .title = "c240-test",
    };
    assert(ricoh_c240_make_job(job, &jp));
    assert(memcmp(job, "GDIJ", 4) == 0);
    assert(be16(job + 8) == 1);
    assert(be16(job + 10) == 456);
    assert(job[12] == 1);
    assert(job[16] == RICOH_C240_GDIJ_DUPLEX_FLAG);
    assert(be16(job + 18) == RICOH_GDI_SETUP_SIZE);
    assert(memcmp(job + 20, jp.timestamp, 4) == 0);
    assert(job[24] == 1);
    assert(job[32] == 1 && job[33] == 3 && job[35] == 2);
    assert(memcmp(job + 56, "c240-test", 9) == 0);
    jp.gradation = 2; /* invalid gradation value */
    assert(!ricoh_c240_make_job(job, &jp));

    ricoh_c240_make_setup(setup, 1, 0, 1, 0);
    assert(memcmp(setup, "GJET", 4) == 0);
    assert(setup[0x94] == 1 && setup[0x95] == 0 && setup[0x96] == 1 && setup[0x97] == 0);

    ricoh_c240_page_params pp = {
        .paper = RICOH_PAPER_LETTER,
        .tray = RICOH_TRAY_MANUAL,
        .media = RICOH_C240_MEDIA_PLAIN,
        .width_pixels = 9856,
        .height_pixels = 6402,
        .page_flags = RICOH_C240_PAGE_BACK,
        .page_number = 2,
        .band_count = 25,
        .paper_width_um = 215900,
        .paper_height_um = 279400,
    };
    assert(ricoh_c240_make_page(page, &pp));
    assert(page[8] == RICOH_PAPER_LETTER);
    assert(page[9] == RICOH_TRAY_MANUAL);
    assert(page[10] == 15);
    assert(RICOH_C240_MEDIA_MIDDLE_THICK == 1 && RICOH_C240_MEDIA_THIN == 18);
    for (size_t off = 16; off < 32; off += 2)
        assert(be16(page + off) == 0x0064);
    assert(page[32] == 1 && page[33] == RICOH_C240_PAGE_BACK);
    assert(be16(page + 34) == 2 && be16(page + 54) == 25);

    /* Letter final band has bh=258 (256 + 2 remainder pad) */
    ricoh_c240_band_params bp = {
        .plane_lengths = { 56, 22040, 46392, 32568 },
        .width_pixels = 9856,
        .line_count = RICOH_C240_MAX_BAND_LINES,
        .band_index = 24,
        .band_count = 25,
    };
    assert(ricoh_c240_make_band_kcmy(band, &bp));
    assert(be32(band + 4) == RICOH_GDI_BAND_LAST);
    assert(be32(band + 8) == 56);
    assert(be32(band + 12) == 22040);
    assert(be32(band + 16) == 46392);
    assert(be32(band + 20) == 32568);
    assert(be16(band + 24) == 9856 && be16(band + 26) == 258);
    bp.line_count = RICOH_C240_MAX_BAND_LINES + 1;
    assert(!ricoh_c240_make_band_kcmy(band, &bp));
}

int main(void)
{
    test_job_records();
    test_official_option_mappings();
    test_page_record_and_endian();
    test_band_flags();
    test_malformed_parameters();
    test_c240_helpers();
    puts("ricoh_gdi tests passed");
    return 0;
}

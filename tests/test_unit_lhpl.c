/*
 * test_unit_lhpl.c — Unit tests and error injection tests for rastertoricohlhpl
 * SPDX-License-Identifier: MIT
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <unistd.h>
#include <cups/raster.h>

typedef struct {
    unsigned char* data;
    size_t         size;
    size_t         cap;
    int            failed;
} Buf;

extern int test_fail_malloc;
extern int test_fail_calloc;
extern int test_fail_realloc;
extern int test_fake_null_time;

void jbig_buf_cb(unsigned char* d, size_t n, void* arg);
void sanitize_pjl_attr(const char* src, char* dst, size_t dst_size, const char* fallback);
void lhpl_xor_checksum(unsigned char* buf, size_t len);
void write_lhpl_sj(int copies);
void write_lhpl_sp(unsigned width, unsigned height, unsigned resolution,
                   unsigned page_width_01mm, unsigned page_height_01mm,
                   const unsigned char* jbig_data, size_t jbig_len);
void write_lhpl_ep(void);
void write_job_header(int copies, unsigned dpi, const char* user, const char* title);
int driver_main_lhpl(int argc, char* argv[]);

int main(int argc, char* argv[])
{
    printf("[*] Running rastertoricohlhpl unit & error injection tests...\n");

    /* Test 1: Buffer expansion and callback */
    Buf b = { (unsigned char*)malloc(16), 0, 16, 0 };
    assert(b.data != NULL);
    unsigned char test_data[64];
    memset(test_data, 0x55, sizeof(test_data));
    jbig_buf_cb(test_data, sizeof(test_data), &b);
    assert(b.size == 64);
    assert(b.cap >= 64);
    free(b.data);

    /* Test 1b: realloc failure in jbig_buf_cb */
    Buf b_fail = { (unsigned char*)malloc(16), 0, 16, 0 };
    test_fail_realloc = 1;
    jbig_buf_cb(test_data, sizeof(test_data), &b_fail);
    test_fail_realloc = 0;
    assert(b_fail.failed == 1);
    assert(b_fail.size == 0);
    /* Once failed, later (smaller) chunks must not be appended to a truncated stream */
    jbig_buf_cb(test_data, 8, &b_fail);
    assert(b_fail.size == 0);
    free(b_fail.data);

    /* Test 2: XOR checksum calculation */
    unsigned char test_chk[8] = { 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x00 };
    lhpl_xor_checksum(test_chk, 8);
    assert(test_chk[7] == (0x01 ^ 0x02 ^ 0x04 ^ 0x08 ^ 0x10 ^ 0x20 ^ 0x40));

    /* Test 3: write_lhpl_sj / sp / ep output generation */
    write_lhpl_sj(1);
    write_lhpl_sp(5120, 6820, 600, 2100, 2970, test_data, sizeof(test_data));
    write_lhpl_sp(5120, 4960, 600, 1480, 2100, test_data, sizeof(test_data));
    write_lhpl_ep();

    /* Test 4: write_job_header fallback with null time */
    test_fake_null_time = 1;
    write_job_header(2, 600, NULL, NULL);
    test_fake_null_time = 0;
    write_job_header(1, 1200, "user", "title");

    /* Test 5: Error injection on driver_main_lhpl */
    if (argc >= 3) {
        char* mono_ras = argv[1];
        char* gray_ras = argv[2];

        /* Calloc failure on page buffer */
        test_fail_calloc = 1;
        char* argv_calloc_fail[] = { "rastertoricohlhpl", "1", "user", "Title", "1", "", mono_ras };
        int rc = driver_main_lhpl(7, argv_calloc_fail);
        assert(rc == 1);
        test_fail_calloc = 0;

        /* Malloc failure on row buffer */
        test_fail_malloc = 1;
        char* argv_malloc_fail[] = { "rastertoricohlhpl", "1", "user", "Title", "1", "", mono_ras };
        rc = driver_main_lhpl(7, argv_malloc_fail);
        assert(rc == 1);
        test_fail_malloc = 0;

        /* Calloc failure on JBIG history lines */
        /* To test calloc failure on history lines, we let the first calloc (page_buf) succeed */
        test_fail_calloc = 2; // will fail on 2nd calloc
        char* argv_jbig_calloc_fail[] = { "rastertoricohlhpl", "1", "user", "Title", "1", "", mono_ras };
        rc = driver_main_lhpl(7, argv_jbig_calloc_fail);
        assert(rc == 1);
        test_fail_calloc = 0;

        /* Realloc failure while JBIG-encoding: job must abort, not emit a truncated page */
        test_fail_realloc = 1;
        char* argv_realloc_fail[] = { "rastertoricohlhpl", "1", "user", "Title", "1", "", mono_ras };
        rc = driver_main_lhpl(7, argv_realloc_fail);
        assert(rc == 1);
        test_fail_realloc = 0;

        /* Test with gray_ras */
        char* argv_gray[] = { "rastertoricohlhpl", "1", "user", "Title", "1", "", gray_ras };
        rc = driver_main_lhpl(7, argv_gray);
        assert(rc == 0);

        /* Test A4, A5 (centering shift), Letter, and Legal page size branches */
        const char* sizes[] = { "A4", "A5", "Letter", "Legal" };
        const unsigned dims[4][2] = { {420, 595}, {420, 595}, {612, 792}, {612, 1008} };
        for (int s = 0; s < 4; s++) {
            char tmp_path[] = "/tmp/lhpl_size_XXXXXX";
            int tfd = mkstemp(tmp_path);
            assert(tfd >= 0);
            cups_raster_t* out_ras = cupsRasterOpen(tfd, CUPS_RASTER_WRITE);
            assert(out_ras != NULL);
            cups_page_header2_t ph;
            memset(&ph, 0, sizeof(ph));
            snprintf(ph.cupsPageSizeName, sizeof(ph.cupsPageSizeName), "%s", sizes[s]);
            ph.PageSize[0] = (s == 0) ? 595 : dims[s][0];
            ph.PageSize[1] = (s == 0) ? 842 : dims[s][1];
            ph.cupsPageSize[0] = (float)ph.PageSize[0];
            ph.cupsPageSize[1] = (float)ph.PageSize[1];
            ph.HWResolution[0] = 600;
            ph.HWResolution[1] = 600;
            ph.cupsWidth = 64;
            ph.cupsHeight = 8;
            ph.cupsBitsPerPixel = 1;
            ph.cupsBitsPerColor = 1;
            ph.cupsNumColors = 1;
            ph.cupsBytesPerLine = 8;
            ph.cupsColorSpace = CUPS_CSPACE_K;
            assert(cupsRasterWriteHeader2(out_ras, &ph) != 0);
            unsigned char row[8];
            memset(row, 0xAA, sizeof(row));
            for (unsigned r = 0; r < ph.cupsHeight; r++) {
                assert(cupsRasterWritePixels(out_ras, row, sizeof(row)) == sizeof(row));
            }
            cupsRasterClose(out_ras);
            close(tfd);

            char* argv_sz[] = { "rastertoricohlhpl", "1", "user", "Title", "1", "", tmp_path };
            rc = driver_main_lhpl(7, argv_sz);
            assert(rc == 0);
            unlink(tmp_path);
        }
    }

    /* Test PJL sanitization and invalid raster rejection */
    {
        char out_clean[64];
        sanitize_pjl_attr("alice\r\n@PJL EVIL=1\"\\", out_clean, sizeof(out_clean), "lp");
        assert(strchr(out_clean, '\r') == NULL && strchr(out_clean, '\n') == NULL);
        assert(strchr(out_clean, '"') == NULL && strchr(out_clean, '\\') == NULL);
        sanitize_pjl_attr("\r\n", out_clean, sizeof(out_clean), "lp");
        assert(strcmp(out_clean, "lp") == 0);

        /* Overflow guard on jbig_buf_cb */
        Buf ob = { NULL, 10, 10, 0 };
        jbig_buf_cb((unsigned char*)"x", (size_t)-1, &ob);
        assert(ob.failed == 1);

        char tmp_path[] = "/tmp/lhpl_bad_XXXXXX";
        int tfd = mkstemp(tmp_path);
        assert(tfd >= 0);
        cups_raster_t* out_ras = cupsRasterOpen(tfd, CUPS_RASTER_WRITE);
        assert(out_ras);
        cups_page_header2_t ph;
        memset(&ph, 0, sizeof(ph));
        ph.HWResolution[0] = ph.HWResolution[1] = 600;
        ph.PageSize[0] = 595; ph.PageSize[1] = 842;
        ph.cupsWidth = 64; ph.cupsHeight = 8;
        ph.cupsBitsPerPixel = 16; /* unsupported */
        ph.cupsBitsPerColor = 16; ph.cupsNumColors = 1;
        ph.cupsColorSpace = CUPS_CSPACE_K;
        ph.cupsBytesPerLine = 128;
        assert(cupsRasterWriteHeader2(out_ras, &ph) != 0);
        cupsRasterClose(out_ras);
        close(tfd);
        char* argv_bad[] = { "rastertoricohlhpl", "1", "user", "bad", "1", "", tmp_path };
        assert(driver_main_lhpl(7, argv_bad) == 1);
        unlink(tmp_path);

        /* 1-bit White/Gray polarity inversion (CUPS_CSPACE_W) */
        char tmp_path2[] = "/tmp/lhpl_w_XXXXXX";
        tfd = mkstemp(tmp_path2);
        assert(tfd >= 0);
        out_ras = cupsRasterOpen(tfd, CUPS_RASTER_WRITE);
        assert(out_ras);
        ph.cupsBitsPerPixel = 1; ph.cupsBitsPerColor = 1; ph.cupsBytesPerLine = 8;
        ph.cupsColorSpace = CUPS_CSPACE_W;
        assert(cupsRasterWriteHeader2(out_ras, &ph) != 0);
        unsigned char wrow[8];
        memset(wrow, 0x55, sizeof(wrow));
        for (unsigned r = 0; r < ph.cupsHeight; r++) {
            assert(cupsRasterWritePixels(out_ras, wrow, sizeof(wrow)) == sizeof(wrow));
        }
        cupsRasterClose(out_ras);
        close(tfd);
        char* argv_w[] = { "rastertoricohlhpl", "1", "user", "w", "1", "", tmp_path2 };
        assert(driver_main_lhpl(7, argv_w) == 0);
        unlink(tmp_path2);
    }

    printf("[PASS] All rastertoricohlhpl unit & error injection tests succeeded.\n");
    return 0;
}

/*
 * rastertoricohddst.c — Universal CUPS raster filter for Ricoh DDST laser printers
 *
 * Supports:
 *   - Ricoh SP 100 / SP 110 / SP 111 / SP 112 series
 *   - Ricoh SP 200 / SP 201 / SP 202 / SP 203 / SP 204 series
 *   - Ricoh SP 210 / SP 211 / SP 212 / SP 213 / SP 220 / SP 230 series
 *   - Ricoh SP 310 / SP 311 / SP 320 / SP 325 / SP 330 / SP 3710 series
 *
 * Based on the reverse engineering work of Aryan Kushwaha (funinkina) and the
 * Ricoh DDST protocol analysis of Alexey (madlynx).
 * Developed and maintained by Ankit Kumar Singh (ankitsingh99) and contributors.
 *
 * SPDX-License-Identifier: MIT
 */

#if !defined(__APPLE__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
#include <sys/types.h>
#include <jbig.h>
#include <cups/cups.h>
#include <cups/raster.h>

#if defined(__GNUC__) || defined(__clang__)
#define POPCOUNT_64(x) (unsigned)__builtin_popcountll(x)
#define POPCOUNT_8(x)  (unsigned)__builtin_popcount(x)
#else
static inline unsigned popcount_64(uint64_t x) {
    x = x - ((x >> 1) & 0x5555555555555555ULL);
    x = (x & 0x3333333333333333ULL) + ((x >> 2) & 0x3333333333333333ULL);
    x = (x + (x >> 4)) & 0x0F0F0F0F0F0F0F0FULL;
    return (unsigned)((x * 0x0101010101010101ULL) >> 56);
}
static inline unsigned popcount_8(unsigned char x) {
    unsigned c = x;
    c = c - ((c >> 1) & 0x55);
    c = (c & 0x33) + ((c >> 2) & 0x33);
    return (c + (c >> 4)) & 0x0F;
}
#define POPCOUNT_64(x) popcount_64(x)
#define POPCOUNT_8(x)  popcount_8(x)
#endif

#ifndef STATIC
#define STATIC static
#endif

#ifdef TESTING
extern int test_fail_malloc;
extern int test_fail_calloc;
extern int test_fail_realloc;
extern int test_fake_null_time;
void* test_mock_malloc(size_t sz);
void* test_mock_calloc(size_t n, size_t sz);
void* test_mock_realloc(void* ptr, size_t sz);
struct tm* test_mock_localtime(const time_t* timep);

#define MALLOC test_mock_malloc
#define CALLOC test_mock_calloc
#define REALLOC test_mock_realloc
#define LOCALTIME test_mock_localtime
#else
#define MALLOC malloc
#define CALLOC calloc
#define REALLOC realloc
#define LOCALTIME localtime
#endif

/* Growable output buffer used as the jbg_enc_out callback target */
typedef struct {
    unsigned char* data;
    size_t         size;
    size_t         cap;
    int            failed; /* set once an allocation fails; further data is dropped */
} Buf;

STATIC void buf_cb(unsigned char* d, size_t n, void* arg)
{
    Buf* b = (Buf*)arg;
    if (b->failed || n > SIZE_MAX - b->size) {
        b->failed = 1;
        return;
    }
    if (b->size + n > b->cap) {
        size_t needed = b->size + n;
        size_t new_cap = (needed <= SIZE_MAX / 2) ? needed * 2 : needed;
        unsigned char* new_data = (unsigned char*)REALLOC(b->data, new_cap);
        if (!new_data) {
            fprintf(stderr, "ERROR: rastertoricohddst: Out of memory expanding buffer\n");
            b->failed = 1;
            return;
        }
        b->data = new_data;
        b->cap = new_cap;
    }
    memcpy(b->data + b->size, d, n);
    b->size += n;
}

STATIC void write_job_header(int copies, int duplex, int tumble, const char* tray)
{
    time_t     now = time(NULL);
    struct tm* t = LOCALTIME(&now);

    fputs("\x1b%-12345X@PJL\r\n", stdout);

    if (t) {
        fprintf(stdout,
            "@PJL SET TIMESTAMP=%04d/%02d/%02d %02d:%02d:%02d\r\n",
            t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
            t->tm_hour, t->tm_min, t->tm_sec);
    } else {
        fprintf(stdout, "@PJL SET TIMESTAMP=2026/01/01 00:00:00\r\n");
    }

    fprintf(stdout,
        "@PJL SET FILENAME=printjob\r\n"
        "@PJL SET COMPRESS=JBIG\r\n"
        "@PJL SET USERNAME=lp\r\n"
        "@PJL SET COVER=OFF\r\n"
        "@PJL SET HOLD=OFF\r\n"
        "@PJL SET PAGESTATUS=START\r\n"
        "@PJL SET COPIES=%d\r\n"
        "@PJL SET MEDIASOURCE=%s\r\n"
        "@PJL SET MEDIATYPE=PLAINRECYCLE\r\n",
        copies,
        tray ? tray : "TRAY1");

    if (duplex) {
        fprintf(stdout,
            "@PJL SET DUPLEX=ON\r\n"
            "@PJL SET BINDING=%s\r\n",
            tumble ? "SHORT" : "LONG");
    } else {
        fprintf(stdout, "@PJL SET DUPLEX=OFF\r\n");
    }
}

/* Count black pixels across a 1-bit packed bitmap using strict-aliasing-safe 64-bit popcount */
STATIC unsigned long count_dots(const unsigned char* bmp, unsigned w, unsigned h)
{
    unsigned stride = (w + 7) / 8;
    size_t total_bytes = (size_t)stride * h;
    unsigned long n = 0;
    size_t i = 0;

    while (i + sizeof(uint64_t) <= total_bytes) {
        uint64_t word = 0;
        memcpy(&word, bmp + i, sizeof(word));
        n += (unsigned long)POPCOUNT_64(word);
        i += sizeof(uint64_t);
    }
    while (i < total_bytes) {
        n += (unsigned long)POPCOUNT_8(bmp[i]);
        i++;
    }

    return n;
}

/*
 * Encode and send one page.
 */
STATIC int write_page(unsigned char* bmp, unsigned w, unsigned h,
    const char* paper, int first_page,
    unsigned dpi, int copies, const char* tray)
{
    size_t initial_cap = ((size_t)w * (size_t)h / 16) + 4096;
    if (initial_cap < (1 << 17)) initial_cap = (1 << 17);

    Buf buf = { (unsigned char*)MALLOC(initial_cap), 0, initial_cap, 0 };
    if (!buf.data) {
        fprintf(stderr, "ERROR: rastertoricohddst: Out of memory allocating page buffer\n");
        return -1;
    }

    struct jbg_enc_state enc;
    unsigned char* planes[1] = { bmp };

    /* Encode first: if compression runs out of memory, abort before any
     * PJL for this page reaches the printer. */
    jbg_enc_init(&enc, w, h, 1, planes, buf_cb, &buf);
    /* Standard Ricoh DDST BIE byte parameters: order 0x03, options 0x48 */
    jbg_enc_options(&enc, 0x03, 0x48, 128, 0, 0);
    jbg_enc_out(&enc);
    jbg_enc_free(&enc);

    if (buf.failed) {
        free(buf.data);
        return -1;
    }

    /* Pages 2+ need their own PAGESTATUS=START + media header.
     * Page 1 inherits these from the job header. */
    if (!first_page) {
        fprintf(stdout,
            "@PJL SET PAGESTATUS=START\r\n"
            "@PJL SET COPIES=%d\r\n"
            "@PJL SET MEDIASOURCE=%s\r\n"
            "@PJL SET MEDIATYPE=PLAINRECYCLE\r\n",
            copies,
            tray ? tray : "TRAY1");
    }

    /* PAPER, PAPERWIDTH, PAPERLENGTH and RESOLUTION are required per page. */
    fprintf(stdout,
        "@PJL SET PAPER=%s\r\n"
        "@PJL SET PAPERWIDTH=%u\r\n"
        "@PJL SET PAPERLENGTH=%u\r\n"
        "@PJL SET RESOLUTION=%u\r\n",
        paper, w, h, dpi);

    fprintf(stdout, "@PJL SET IMAGELEN=%zu\r\n", buf.size);
    if (fwrite(buf.data, 1, buf.size, stdout) != buf.size || ferror(stdout)) {
        free(buf.data);
        return -1;
    }

    /* DOTCOUNT + PAGESTATUS=END triggers paper feed/eject */
    unsigned long dots = count_dots(bmp, w, h);
    fprintf(stdout,
        "@PJL SET DOTCOUNT=%lu\r\n"
        "@PJL SET PAGESTATUS=END\r\n",
        dots);
    fflush(stdout);

    free(buf.data);
    return 0;
}

/*
 * Map the CUPS page size (in points) to the DDST PAPER name.
 * Sizes are matched in portrait orientation with a few points of tolerance.
 * Unknown sizes fall back to the original width/length heuristic.
 *
 * NOTE: A5/A6/JISB5/EXECUTIVE use Ricoh's usual PJL paper names and have not
 * yet been confirmed on DDST hardware.
 */
STATIC const char* map_paper_name(unsigned width_pt, unsigned length_pt)
{
    static const struct { unsigned w, l; const char* name; } sizes[] = {
        { 595,  842, "A4"        },
        { 612,  792, "LETTER"    },
        { 612, 1008, "LEGAL"     },
        { 420,  595, "A5"        },
        { 298,  420, "A6"        },
        { 516,  729, "JISB5"     },
        { 522,  756, "EXECUTIVE" },
    };
    unsigned w = width_pt < length_pt ? width_pt : length_pt;
    unsigned l = width_pt < length_pt ? length_pt : width_pt;

    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
        if (w + 3 >= sizes[i].w && w <= sizes[i].w + 3 &&
            l + 3 >= sizes[i].l && l <= sizes[i].l + 3) {
            return sizes[i].name;
        }
    }

    if (length_pt > 900) return "LEGAL";
    if (width_pt > 600)  return "LETTER";
    return "A4";
}

/*
 * macOS cgpdftoraster sends only the imageable area: cupsWidth/cupsHeight
 * cover ImagingBoundingBox. Ghostscript (Linux) sends the full page. The
 * printer always places the bitmap at the paper's top-left corner, so an
 * imageable-area bitmap prints shifted up and left by the page margins.
 * Pad it onto a full-page bitmap.
 *
 * Returns src unchanged when no padding is needed, a new bitmap otherwise,
 * or NULL if that allocation fails.
 */
STATIC unsigned char* pad_to_page(unsigned char* src, unsigned src_stride,
    unsigned w, unsigned h, const cups_page_header2_t* hdr,
    unsigned* out_w, unsigned* out_h)
{
    unsigned xdpi = hdr->HWResolution[0];
    unsigned ydpi = hdr->HWResolution[1];
    const unsigned* bb = hdr->ImagingBoundingBox; /* points: left bottom right top */

    *out_w = w;
    *out_h = h;
    if (!xdpi || !ydpi || bb[2] <= bb[0] || bb[3] <= bb[1] || bb[3] > hdr->PageSize[1])
        return src;

    unsigned full_w = (unsigned)(((unsigned long)hdr->PageSize[0] * xdpi + 36) / 72);
    unsigned full_h = (unsigned)(((unsigned long)hdr->PageSize[1] * ydpi + 36) / 72);
    unsigned left   = (unsigned)(((unsigned long)bb[0] * xdpi + 36) / 72);
    unsigned top    = (unsigned)(((unsigned long)(hdr->PageSize[1] - bb[3]) * ydpi + 36) / 72);

    /* Already a full-page bitmap, or the box doesn't fit the page: leave it. */
    if ((w + 8 >= full_w && h + 8 >= full_h) || left + w > full_w || top + h > full_h)
        return src;

    unsigned dst_stride = (full_w + 7) / 8;
    unsigned char* dst = (unsigned char*)CALLOC((size_t)dst_stride, full_h);
    if (!dst)
        return NULL;

    for (unsigned y = 0; y < h; y++) {
        const unsigned char* s = src + (size_t)y * src_stride;
        unsigned char* d = dst + (size_t)(y + top) * dst_stride;
        for (unsigned x = 0; x < w; x++) {
            if (s[x >> 3] & (0x80 >> (x & 7))) {
                unsigned dx = x + left;
                d[dx >> 3] |= (unsigned char)(0x80 >> (dx & 7));
            }
        }
    }

    *out_w = full_w;
    *out_h = full_h;
    return dst;
}

static int parse_copies(const char* arg)
{
    char* end = NULL;
    long val;

    errno = 0;
    val = strtol(arg, &end, 10);
    return (errno == 0 && end != arg && *end == '\0' && val >= 1 && val <= INT_MAX)
        ? (int)val : 1;
}

int main(int argc, char* argv[])
{
    int copies = 1;
    int fd = 0;
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = SIG_IGN;
    sigemptyset(&sa.sa_mask);
    (void)sigaction(SIGPIPE, &sa, NULL);

    /*
     * Standard CUPS filter argument handling:
     * argv[1] = Job ID
     * argv[2] = User
     * argv[3] = Title
     * argv[4] = Number of copies
     * argv[5] = Options
     * argv[6] = Optional filename
     */
    if (argc >= 5 && argv[4]) {
        copies = parse_copies(argv[4]);
    }

    if (argc >= 7 && argv[6] && argv[6][0] != '\0') {
        fd = open(argv[6], O_RDONLY);
        if (fd < 0) {
            fprintf(stderr, "ERROR: rastertoricohddst: Unable to open print file '%s'\n", argv[6]);
            return 1;
        }
    }

    cups_raster_t* ras = cupsRasterOpen(fd, CUPS_RASTER_READ);
    if (!ras) {
        fprintf(stderr, "ERROR: rastertoricohddst: Unable to open raster stream\n");
        if (fd != 0) close(fd);
        return 1;
    }

    cups_page_header2_t hdr;
    int                 page = 0;
    int                 job_header_written = 0;

    while (cupsRasterReadHeader2(ras, &hdr)) {
        unsigned w = hdr.cupsWidth;
        unsigned h = hdr.cupsHeight;
        unsigned bpp = hdr.cupsBitsPerPixel;
        unsigned cspace = hdr.cupsColorSpace;
        unsigned dpi = hdr.HWResolution[0];
        unsigned stride = hdr.cupsBytesPerLine;

        size_t min_stride = (bpp == 1) ? ((size_t)w + 7) / 8 : (size_t)w * (bpp / 8);
        if (w == 0 || h == 0 || (bpp != 1 && bpp != 8 && bpp != 24) || stride < min_stride || h > SIZE_MAX / stride) {
            fprintf(stderr, "ERROR: rastertoricohddst: Invalid raster dimensions or stride\n");
            cupsRasterClose(ras);
            if (fd != 0) close(fd);
            return 1;
        }

        const char* paper = map_paper_name(hdr.PageSize[0], hdr.PageSize[1]);
        const char* tray = (hdr.MediaPosition == 1) ? "MANUAL" : "TRAY1";
        int duplex = (hdr.Duplex != 0);
        int tumble = (hdr.Tumble != 0);

        if (!job_header_written) {
            write_job_header(copies, duplex, tumble, tray);
            job_header_written = 1;
        }

        unsigned char* bmp = (unsigned char*)MALLOC((size_t)stride * h);
        if (!bmp) {
            fprintf(stderr, "ERROR: rastertoricohddst: Out of memory allocating raster bitmap\n");
            cupsRasterClose(ras);
            if (fd != 0) close(fd);
            return 1;
        }

        for (unsigned y = 0; y < h; y++) {
            if (cupsRasterReadPixels(ras, bmp + (size_t)y * stride, stride) != stride) {
                fprintf(stderr, "ERROR: rastertoricohddst: Short read on raster scanline %u\n", y);
                free(bmp);
                cupsRasterClose(ras);
                if (fd != 0) close(fd);
                return 1;
            }
        }

        /* 1-bit monochrome conversion fallback if pipeline delivers 8-bit gray or 24-bit RGB */
        unsigned char* bmp1 = bmp;
        if (bpp > 1) {
            unsigned stride1 = (w + 7) / 8;
            bmp1 = (unsigned char*)CALLOC(stride1, h);
            if (!bmp1) {
                fprintf(stderr, "ERROR: rastertoricohddst: Out of memory allocating 1-bit conversion buffer\n");
                free(bmp);
                cupsRasterClose(ras);
                if (fd != 0) close(fd);
                return 1;
            }

            int is_cspace_k = (cspace == 3);

            if (bpp == 8) {
                for (unsigned y = 0; y < h; y++) {
                    const unsigned char* src = bmp + y * stride;
                    unsigned char* dst = bmp1 + y * stride1;
                    for (unsigned x = 0; x < w; ) {
                        unsigned char acc = 0;
                        for (int bit = 0; bit < 8 && x < w; bit++, x++) {
                            unsigned char px = src[x];
                            int black = is_cspace_k ? (px > 128) : (px < 128);
                            acc = (unsigned char)((acc << 1) | (black ? 1 : 0));
                        }
                        if (x >= w && (w & 7) != 0) {
                            acc <<= (8 - (w & 7));
                        }
                        *dst++ = acc;
                    }
                }
            } else {
                /* 24-bit RGB with fast ITU-R BT.601 integer luminance */
                for (unsigned y = 0; y < h; y++) {
                    const unsigned char* src = bmp + y * stride;
                    unsigned char* dst = bmp1 + y * stride1;
                    for (unsigned x = 0; x < w; ) {
                        unsigned char acc = 0;
                        for (int bit = 0; bit < 8 && x < w; bit++, x++) {
                            unsigned r = src[x * 3];
                            unsigned g = src[x * 3 + 1];
                            unsigned b_val = src[x * 3 + 2];
                            unsigned char px = (unsigned char)((r * 77 + g * 150 + b_val * 29) >> 8);
                            int black = is_cspace_k ? (px > 128) : (px < 128);
                            acc = (unsigned char)((acc << 1) | (black ? 1 : 0));
                        }
                        if (x >= w && (w & 7) != 0) {
                            acc <<= (8 - (w & 7));
                        }
                        *dst++ = acc;
                    }
                }
            }
        }

        unsigned pw, ph;
        unsigned char* page_bmp = pad_to_page(bmp1, (bpp > 1) ? (w + 7) / 8 : stride,
                                              w, h, &hdr, &pw, &ph);
        if (!page_bmp) {
            fprintf(stderr, "ERROR: rastertoricohddst: Out of memory padding page to full size\n");
            if (bpp > 1) free(bmp1);
            free(bmp);
            cupsRasterClose(ras);
            if (fd != 0) close(fd);
            return 1;
        }

        int page_rc = write_page(page_bmp, pw, ph, paper, page == 0, dpi, copies, tray);
        if (page_bmp != bmp1) {
            free(page_bmp);
        }
        if (bpp > 1) {
            free(bmp1);
        }
        free(bmp);
        if (page_rc != 0) {
            fprintf(stderr, "ERROR: rastertoricohddst: Aborting job, page %d could not be encoded\n", page + 1);
            cupsRasterClose(ras);
            if (fd != 0) close(fd);
            return 1;
        }

        page++;
        fprintf(stderr, "PAGE: %d %d\n", page, copies);
    }

    if (!job_header_written) {
        write_job_header(copies, 0, 0, "TRAY1");
    }

    cupsRasterClose(ras);
    if (fd != 0) {
        close(fd);
    }

    fputs("@PJL EOJ\r\n\x1b%-12345X\r\n", stdout);
    fflush(stdout);

    return 0;
}

/*
 * Clean-room CUPS raster filter for the Ricoh SP 210 binary GDI protocol.
 *
 * Protocol layout and option identifiers were independently observed from
 * the vendor's unstripped Linux filter and public PPD. No vendor code or
 * binary data is included here.
 *
 * SPDX-License-Identifier: MIT
 */

#if !defined(__APPLE__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include "gdi/ricoh_gdi.h"
#include "gdi/ricoh_jbig.h"

#include <cups/cups.h>
#include <cups/raster.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

static volatile sig_atomic_t cancelled;

static void handle_cancel(int signal_number)
{
    (void)signal_number;
    cancelled = 1;
}

static int write_bytes(FILE *output, const void *data, size_t size)
{
    return size == 0 || fwrite(data, 1, size, output) == size;
}

static const char *get_option(const char *name, int count, cups_option_t *options)
{
    return cupsGetOption(name, count, options);
}

static int option_true(const char *value)
{
    return value && (!strcasecmp(value, "true") || !strcasecmp(value, "on") ||
                     !strcmp(value, "1"));
}

static uint8_t map_paper(unsigned width, unsigned height)
{
    struct paper_entry {
        unsigned width;
        unsigned height;
        uint8_t code;
    };
    static const struct paper_entry papers[] = {
        { 595, 842, RICOH_PAPER_A4 },
        { 516, 729, RICOH_PAPER_B5 },
        { 420, 595, RICOH_PAPER_A5 },
        { 298, 420, RICOH_PAPER_A6 },
        { 363, 516, RICOH_PAPER_B6 },
        { 612, 1008, RICOH_PAPER_LEGAL },
        { 612, 792, RICOH_PAPER_LETTER },
        { 522, 756, RICOH_PAPER_EXECUTIVE },
        { 396, 612, RICOH_PAPER_HALF_LETTER },
        { 522, 737, RICOH_PAPER_16K },
        { 553, 765, RICOH_PAPER_16K1 },
        { 558, 774, RICOH_PAPER_16K2 },
    };

    for (size_t i = 0; i < sizeof(papers) / sizeof(papers[0]); ++i) {
        if (width == papers[i].width && height == papers[i].height)
            return papers[i].code;
    }
    return RICOH_PAPER_CUSTOM;
}

static uint8_t map_tray(const char *option, unsigned media_position)
{
    if (option) {
        if (!strcasecmp(option, "Manual"))
            return RICOH_TRAY_MANUAL;
        if (!strcasecmp(option, "Tray1"))
            return RICOH_TRAY_1;
        if (!strcasecmp(option, "Auto"))
            return RICOH_TRAY_AUTO;
    }
    return media_position == 1 ? RICOH_TRAY_MANUAL : RICOH_TRAY_1;
}

static uint8_t map_media(const char *option, unsigned media_type)
{
    if (option) {
        if (!strcasecmp(option, "Thin"))
            return RICOH_MEDIA_THIN;
        if (!strcasecmp(option, "Plain1"))
            return RICOH_MEDIA_PLAIN;
        if (!strcasecmp(option, "Recycled"))
            return RICOH_MEDIA_RECYCLED;
        if (!strcasecmp(option, "Thick"))
            return RICOH_MEDIA_THICK;
        return RICOH_MEDIA_PLAIN_RECYCLED;
    }
    switch (media_type) {
    case 1:
        return RICOH_MEDIA_THIN;
    case 2:
        return RICOH_MEDIA_PLAIN;
    case 3:
        return RICOH_MEDIA_RECYCLED;
    case 4:
        return RICOH_MEDIA_THICK;
    default:
        return RICOH_MEDIA_PLAIN_RECYCLED;
    }
}

static uint32_t points_to_micrometres(unsigned points)
{
    float value = (float)(((double)points / 72.0) * 25.4 * 1000.0);
    return (uint32_t)value;
}

static int validate_raster_layout(const cups_page_header2_t *header)
{
    size_t minimum_stride;

    if (header->cupsColorOrder != CUPS_ORDER_CHUNKED)
        return 0;

    switch (header->cupsBitsPerPixel) {
    case 1:
        if (header->cupsBitsPerColor != 1 ||
            (header->cupsColorSpace != CUPS_CSPACE_K &&
             header->cupsColorSpace != CUPS_CSPACE_W))
            return 0;
        minimum_stride = (header->cupsWidth + 7u) / 8u;
        break;
    case 8:
        if (header->cupsBitsPerColor != 8 ||
            (header->cupsColorSpace != CUPS_CSPACE_K &&
             header->cupsColorSpace != CUPS_CSPACE_W))
            return 0;
        minimum_stride = header->cupsWidth;
        break;
    case 24:
        if (header->cupsBitsPerColor != 8 ||
            (header->cupsColorSpace != CUPS_CSPACE_RGB &&
             header->cupsColorSpace != CUPS_CSPACE_SRGB &&
             header->cupsColorSpace != CUPS_CSPACE_ADOBERGB))
            return 0;
        minimum_stride = header->cupsWidth;
        if (minimum_stride > SIZE_MAX / 3u)
            return 0;
        minimum_stride *= 3u;
        break;
    default:
        return 0;
    }

    return header->cupsBytesPerLine >= minimum_stride;
}

static int convert_page(cups_raster_t *raster, const cups_page_header2_t *header,
                        uint16_t aligned_width, uint8_t **bitmap_out)
{
    size_t source_stride = header->cupsBytesPerLine;
    size_t target_stride = aligned_width / 8u;
    size_t bitmap_size;
    uint8_t *source;
    uint8_t *bitmap;

    if (source_stride == 0 || header->cupsHeight > SIZE_MAX / target_stride)
        return 0;
    bitmap_size = target_stride * header->cupsHeight;
    source = malloc(source_stride);
    bitmap = calloc(1, bitmap_size);
    if (!source || !bitmap) {
        free(source);
        free(bitmap);
        return 0;
    }

    for (unsigned y = 0; y < header->cupsHeight; ++y) {
        if (cancelled ||
            cupsRasterReadPixels(raster, source, (unsigned)source_stride) !=
                source_stride) {
            free(source);
            free(bitmap);
            return 0;
        }
        for (unsigned x = 0; x < header->cupsWidth; ++x) {
            int black;

            if (header->cupsBitsPerPixel == 1) {
                int set = (source[x / 8u] & (0x80u >> (x & 7u))) != 0;
                black = header->cupsColorSpace == CUPS_CSPACE_K ? set : !set;
            } else if (header->cupsBitsPerPixel == 8) {
                uint8_t value = source[x];
                black = header->cupsColorSpace == CUPS_CSPACE_K
                            ? value > 127
                            : value < 128;
            } else if (header->cupsBitsPerPixel == 24) {
                unsigned value = source[x * 3u] + source[x * 3u + 1] +
                                 source[x * 3u + 2];
                black = value < 3u * 128u;
            } else {
                free(source);
                free(bitmap);
                return 0;
            }
            if (black) {
                bitmap[y * target_stride + x / 8u] |=
                    (uint8_t)(0x80u >> (x & 7u));
            }
        }
    }
    free(source);
    *bitmap_out = bitmap;
    return 1;
}

static int write_page(FILE *output, const cups_page_header2_t *header,
                      uint16_t page_number, uint8_t paper, uint8_t tray,
                      uint8_t media, uint8_t *bitmap)
{
    uint16_t aligned_width = ricoh_gdi_align_width(header->cupsWidth);
    uint16_t bands = ricoh_gdi_band_count(header->cupsHeight);
    size_t stride = aligned_width / 8u;
    uint8_t page_record[RICOH_GDI_PAGE_SIZE];
    ricoh_gdi_page_params page = {
        .paper = paper,
        .tray = tray,
        .media = media,
        .width_pixels = aligned_width,
        .height_pixels = (uint16_t)header->cupsHeight,
        .vertical_margin_pixels =
            (uint16_t)(((header->PageSize[1] -
                         header->ImagingBoundingBox[3]) *
                        header->HWResolution[1]) /
                       72u),
        .horizontal_margin_pixels =
            (uint16_t)((header->ImagingBoundingBox[0] *
                        header->HWResolution[0]) /
                       72u),
        .page_number = page_number,
        .band_count = bands,
        .paper_width_um = points_to_micrometres(header->PageSize[0]),
        .paper_height_um = points_to_micrometres(header->PageSize[1]),
        /*
         * Bit 0x20 is reserved for a synthetic duplex padding page in the
         * reference protocol. A real, empty one-sided page remains ordinary.
         */
        .blank = 0,
    };

    if (!ricoh_gdi_make_page(page_record, &page) ||
        !write_bytes(output, page_record, sizeof(page_record)))
        return 0;

    for (uint32_t index = 0; index < bands; ++index) {
        uint32_t first_line = index * RICOH_GDI_BAND_LINES;
        uint16_t lines = (uint16_t)(header->cupsHeight - first_line);
        uint8_t band_record[RICOH_GDI_BAND_SIZE];
        uint8_t *compressed = NULL;
        size_t compressed_size = 0;
        ricoh_gdi_band_params band;

        if (lines > RICOH_GDI_BAND_LINES)
            lines = RICOH_GDI_BAND_LINES;
        if (cancelled ||
            !ricoh_jbig_compress(bitmap + first_line * stride, aligned_width,
                                 lines, stride, &compressed,
                                 &compressed_size) ||
            compressed_size > UINT32_MAX) {
            free(compressed);
            return 0;
        }
        band.payload_size = (uint32_t)compressed_size;
        band.width_pixels = aligned_width;
        band.line_count = lines;
        band.band_index = index;
        band.band_count = bands;
        if (!ricoh_gdi_make_band(band_record, &band) ||
            !write_bytes(output, band_record, sizeof(band_record)) ||
            !write_bytes(output, compressed, compressed_size)) {
            free(compressed);
            return 0;
        }
        free(compressed);
    }
    return 1;
}

static int parse_copies(const char *arg, int *out_copies)
{
    char *end = NULL;
    long value;

    if (!arg || *arg == '\0')
        return 0;
    errno = 0;
    value = strtol(arg, &end, 10);
    if (errno != 0 || end == arg || *end != '\0' || value < 1 || value > 65535)
        return 0;
    *out_copies = (int)value;
    return 1;
}

static void install_cancel_handlers(void)
{
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_cancel;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    (void)sigaction(SIGTERM, &sa, NULL);
    (void)sigaction(SIGPIPE, &sa, NULL);
}

int main(int argc, char **argv)
{
    const char *output_path;
    const char *toner_option;
    const char *tray_option;
    const char *media_option;
    cups_option_t *options = NULL;
    cups_raster_t *raster = NULL;
    cups_page_header2_t header;
    FILE *output = stdout;
    int option_count = 0;
    int input_fd = STDIN_FILENO;
    int copies;
    int page_count = 0;
    int job_started = 0;
    int success = 0;

    if (argc < 6 || argc > 7) {
        fprintf(stderr, "ERROR: rastertoricohgdi: invalid filter arguments\n");
        return 1;
    }
    if (!parse_copies(argv[4], &copies)) {
        fprintf(stderr, "ERROR: rastertoricohgdi: invalid copy count\n");
        return 1;
    }
    if (argc == 7) {
        input_fd = open(argv[6], O_RDONLY);
        if (input_fd < 0) {
            fprintf(stderr, "ERROR: rastertoricohgdi: cannot open input\n");
            return 1;
        }
    }

    output_path = getenv("RICOH_OUTPUT_FILE");
    if (output_path && *output_path) {
        int out_fd = open(output_path, O_WRONLY | O_CREAT | O_TRUNC
#ifdef O_NOFOLLOW
                          | O_NOFOLLOW
#endif
                          , 0600);
        output = (out_fd >= 0) ? fdopen(out_fd, "wb") : NULL;
        if (!output) {
            if (out_fd >= 0) close(out_fd);
            fprintf(stderr, "ERROR: rastertoricohgdi: cannot open safe output\n");
            if (input_fd != STDIN_FILENO)
                close(input_fd);
            return 1;
        }
    }

    install_cancel_handlers();
    option_count = cupsParseOptions(argv[5], 0, &options);
    toner_option = get_option("TonerSave", option_count, options);
    tray_option = get_option("InputSlot", option_count, options);
    media_option = get_option("MediaType", option_count, options);

    raster = cupsRasterOpen(input_fd, CUPS_RASTER_READ);
    if (!raster)
        goto cleanup;

    while (!cancelled && cupsRasterReadHeader2(raster, &header)) {
        uint16_t aligned_width = ricoh_gdi_align_width(header.cupsWidth);
        uint16_t bands = ricoh_gdi_band_count(header.cupsHeight);
        uint8_t *bitmap = NULL;

        if (!aligned_width || !bands || header.cupsHeight > UINT16_MAX ||
            header.HWResolution[0] != 600 ||
            header.HWResolution[1] != 600 ||
            header.ImagingBoundingBox[3] > header.PageSize[1] ||
            !validate_raster_layout(&header))
            goto cleanup;

        if (!job_started) {
            uint8_t job_record[RICOH_GDI_JOB_SIZE];
            uint8_t setup_record[RICOH_GDI_SETUP_SIZE];
            ricoh_gdi_job_params job = {
                .copies = (uint16_t)copies,
                .toner_save = option_true(toner_option),
                .edge_smoothing = 0,
                .collate = header.Collate != 0,
                .title = argv[3],
            };

            if (!ricoh_gdi_make_job(job_record, &job))
                goto cleanup;
            ricoh_gdi_make_setup(setup_record);
            if (!write_bytes(output, job_record, sizeof(job_record)) ||
                !write_bytes(output, setup_record, sizeof(setup_record)))
                goto cleanup;
            job_started = 1;
        }

        if (!convert_page(raster, &header, aligned_width, &bitmap))
            goto cleanup;

        ++page_count;
        if (!write_page(output, &header, (uint16_t)page_count,
                        map_paper(header.PageSize[0], header.PageSize[1]),
                        map_tray(tray_option, header.MediaPosition),
                        map_media(media_option, header.cupsMediaType),
                        bitmap)) {
            free(bitmap);
            goto cleanup;
        }
        free(bitmap);
        fprintf(stderr, "PAGE: %d %d\n", page_count, copies);
    }

    if (!job_started || cancelled)
        goto cleanup;
    if (!write_bytes(output, ricoh_gdi_job_end, sizeof(ricoh_gdi_job_end)))
        goto cleanup;
    success = fflush(output) == 0;

cleanup:
    if (!success && job_started)
        (void)write_bytes(output, ricoh_gdi_cancel, sizeof(ricoh_gdi_cancel));
    if (raster)
        cupsRasterClose(raster);
    cupsFreeOptions(option_count, options);
    if (input_fd != STDIN_FILENO)
        close(input_fd);
    if (output != stdout)
        fclose(output);
    if (!success)
        fprintf(stderr, "ERROR: rastertoricohgdi: invalid or incomplete raster job\n");
    return success ? 0 : 1;
}

/*
 * Standalone fuzz / stress harness for libricohwire helpers, GDI framing,
 * and RtScan protocol bounds. Compiles both with -DFUZZING_ENGINE (libFuzzer)
 * and as a standalone deterministic stress runner under ASan/UBSan.
 *
 * SPDX-License-Identifier: MIT
 */

#include "ricohwire.h"
#include "gdi/ricoh_gdi.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    char text[512];
    char out[512];
    size_t copy = size < sizeof(text) - 1 ? size : sizeof(text) - 1;
    memcpy(text, data, copy);
    text[copy] = '\0';

    ricoh_sanitize_pjl_value(text, out, sizeof(out));
    ricoh_redact_serials(text, out, sizeof(out));
    (void)ricoh_lhpl_xor(data, size);

    uint16_t vid = size >= 2 ? (uint16_t)(((uint32_t)data[0] << 8) | data[1]) : 0;
    uint16_t pid = size >= 4 ? (uint16_t)(((uint32_t)data[2] << 8) | data[3]) : 0;
    (void)ricoh_match_device(vid, pid, text);

    uint32_t w = size >= 8
        ? (((uint32_t)data[4] << 24) | ((uint32_t)data[5] << 16) | ((uint32_t)data[6] << 8) | data[7])
        : 0;
    (void)ricoh_gdi_align_width(w);
    (void)ricoh_gdi_band_count(w);

    uint8_t job[RICOH_GDI_JOB_SIZE];
    ricoh_gdi_job_params jp = { .copies = (uint16_t)(vid ? vid : 1), .toner_save = pid & 1, .edge_smoothing = 0, .collate = pid & 2, .title = text };
    (void)ricoh_gdi_make_job(job, &jp);
    return 0;
}

#ifndef FUZZING_ENGINE
int main(void)
{
    uint8_t seed[256];
    uint32_t state = 0x12345678u;
    for (int iter = 0; iter < 5000; iter++) {
        size_t len = (size_t)(state % sizeof(seed));
        for (size_t i = 0; i < len; i++) {
            state = state * 1664525u + 1013904223u;
            seed[i] = (uint8_t)(state >> 24);
        }
        (void)LLVMFuzzerTestOneInput(seed, len);
    }
    printf("[PASS] Parser fuzz smoke harness completed 5000 iterations.\n");
    return 0;
}
#endif

/*
 * Unit tests for libricohwire (error taxonomy, checked math, PJL sanitization,
 * serial redaction, LHPL framing helpers, and quirks matching).
 *
 * SPDX-License-Identifier: MIT
 */

#include "ricohwire.h"

#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    size_t out = 0;
    char buf[128];
    uint8_t frame[64];

    /* Checked arithmetic */
    assert(ricoh_checked_mul_size(100, 200, &out) && out == 20000);
    assert(!ricoh_checked_mul_size(SIZE_MAX, 2, &out));
    assert(ricoh_checked_add_size(10, 20, &out) && out == 30);
    assert(!ricoh_checked_add_size(SIZE_MAX, 1, &out));

    /* PJL sanitization removes CR/LF/ESC/quotes/backslashes */
    ricoh_sanitize_pjl_value("doc\r\n@PJL SET X=1\x1b\"\\", buf, sizeof(buf));
    assert(strchr(buf, '\r') == NULL);
    assert(strchr(buf, '\n') == NULL);
    assert(strchr(buf, 0x1b) == NULL);
    assert(strchr(buf, '"') == NULL);
    assert(strchr(buf, '\\') == NULL);

    /* Serial redaction */
    ricoh_redact_serials("usb://RICOH/SP%20200?serial=SECRET123&mode=1", buf, sizeof(buf));
    assert(strstr(buf, "SECRET123") == NULL);
    assert(strstr(buf, "serial=<REDACTED>") != NULL);

    /* LHPL frame builder & XOR checksum */
    ricoh_lhpl_build_sj(frame, 3);
    assert(frame[0] == 0x1b && frame[4] == 's' && frame[5] == 'j' && frame[8] == 3);
    assert(ricoh_lhpl_xor(frame, 63) == frame[63]);
    ricoh_lhpl_build_ep(frame);
    assert(frame[4] == 'e' && frame[5] == 'p');
    assert(ricoh_lhpl_xor(frame, 63) == frame[63]);

    /* Quirks matching: exact verified, specific token > shorter token, candidate, unknown */
    ricoh_match_result_t m;
    m = ricoh_match_device(0x17ef, 0x5439, NULL);
    assert(m.quirk && strcmp(m.quirk->model_id, "lenovo-lj2268") == 0 && m.safe_to_auto_install == 1);

    m = ricoh_match_device(0, 0, "usb://RICOH/SP%20210SU");
    assert(m.quirk && strcmp(m.quirk->model_id, "ricoh-sp-210su") == 0 && m.quirk->protocol == RICOH_PROTO_GDI);
    assert(m.safe_to_auto_install == 0 && m.requires_confirmation == 1);

    m = ricoh_match_device(0, 0, "usb://Lenovo/M7208");
    assert(m.quirk && m.quirk->print_status == RICOH_SUPPORT_PROTOCOL_CANDIDATE && m.safe_to_auto_install == 0);

    m = ricoh_match_device(0xdead, 0xbeef, "usb://Unknown/Mystery9000");
    assert(m.quirk == NULL && m.safe_to_auto_install == 0);

    /* Error info lookup */
    assert(strcmp(ricoh_error_info(RICOH_ERR_DISCONNECTED)->id, "DISCONNECTED") == 0);
    assert(strcmp(ricoh_error_info(RICOH_ERR_OVERFLOW)->id, "OVERFLOW") == 0);

    printf("[PASS] libricohwire unit tests passed.\n");
    return 0;
}

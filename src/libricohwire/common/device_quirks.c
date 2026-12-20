#include "ricohwire.h"

#include <ctype.h>
#include <stddef.h>
#include <string.h>

/*
 * Declarative quirks table synchronized with registry/devices.json.
 * No invented USB VID/PID entries: unknown IDs remain 0x0000.
 */
static const ricoh_device_quirk_t k_quirks[] = {
    { 0x0000, 0x0000, "ricoh-sp-200", "SP 200", RICOH_PROTO_DDST, "rastertoricohddst", "ppd/ricoh-sp200.ppd",
      1200, 600, 128, 0, 0, RICOH_SUPPORT_VERIFIED, RICOH_SUPPORT_UNSUPPORTED,
      RICOH_FLAG_VERIFIED_HW | RICOH_FLAG_DUPLEX_MANUAL },
    { 0x0000, 0x0000, "ricoh-sp-203sfnw", "SP 203", RICOH_PROTO_DDST, "rastertoricohddst", "ppd/ricoh-sp200.ppd",
      1200, 600, 128, 0, 0, RICOH_SUPPORT_VERIFIED, RICOH_SUPPORT_UNKNOWN,
      RICOH_FLAG_VERIFIED_HW | RICOH_FLAG_DUPLEX_MANUAL },
    { 0x0000, 0x0000, "ricoh-sp-150", "SP 150", RICOH_PROTO_LHPL, "rastertoricohlhpl", "ppd/ricoh-sp150.ppd",
      600, 600, 128, 128, 0, RICOH_SUPPORT_VERIFIED, RICOH_SUPPORT_UNKNOWN,
      RICOH_FLAG_VERIFIED_HW | RICOH_FLAG_DUPLEX_MANUAL },
    { 0x17ef, 0x5439, "lenovo-lj2268", "LJ2268", RICOH_PROTO_LHPL, "rastertoricohlhpl", "ppd/ricoh-sp150.ppd",
      600, 600, 128, 128, 0, RICOH_SUPPORT_VERIFIED, RICOH_SUPPORT_UNSUPPORTED,
      RICOH_FLAG_VERIFIED_HW | RICOH_FLAG_DUPLEX_MANUAL },
    { 0x05ca, 0x044f, "ricoh-sp-210su", "SP 210SU", RICOH_PROTO_GDI, "rastertoricohgdi", "ppd/ricoh-sp210su.ppd",
      600, 600, 256, 0, 32, RICOH_SUPPORT_IMPLEMENTED_UNVERIFIED, RICOH_SUPPORT_IMPLEMENTED_UNVERIFIED,
      RICOH_FLAG_DUPLEX_MANUAL | RICOH_FLAG_HAS_RTSCAN },
    { 0x05ca, 0x042c, "ricoh-sp-100", "SP 100", RICOH_PROTO_DDST, "rastertoricohddst", "ppd/ricoh-sp100.ppd",
      600, 600, 128, 0, 0, RICOH_SUPPORT_IMPLEMENTED_UNVERIFIED, RICOH_SUPPORT_IMPLEMENTED_UNVERIFIED,
      RICOH_FLAG_DUPLEX_MANUAL | RICOH_FLAG_HAS_RTSCAN },
    { 0x05ca, 0x0448, "ricoh-sp-111", "SP 111", RICOH_PROTO_DDST, "rastertoricohddst", "ppd/ricoh-sp111.ppd",
      1200, 600, 128, 0, 0, RICOH_SUPPORT_IMPLEMENTED_UNVERIFIED, RICOH_SUPPORT_IMPLEMENTED_UNVERIFIED,
      RICOH_FLAG_DUPLEX_MANUAL | RICOH_FLAG_HAS_RTSCAN },
    { 0x0000, 0x0000, "ricoh-sp-210", "SP 210", RICOH_PROTO_DDST, "rastertoricohddst", "ppd/ricoh-sp210.ppd",
      1200, 600, 128, 0, 0, RICOH_SUPPORT_IMPLEMENTED_UNVERIFIED, RICOH_SUPPORT_UNKNOWN,
      RICOH_FLAG_DUPLEX_MANUAL },
    { 0x0000, 0x0000, "ricoh-sp-230", "SP 230", RICOH_PROTO_DDST, "rastertoricohddst", "ppd/ricoh-sp230.ppd",
      1200, 600, 128, 0, 0, RICOH_SUPPORT_IMPLEMENTED_UNVERIFIED, RICOH_SUPPORT_UNKNOWN,
      RICOH_FLAG_DUPLEX_AUTO_EXP },
    { 0x0000, 0x0000, "ricoh-sp-310", "SP 310", RICOH_PROTO_DDST, "rastertoricohddst", "ppd/ricoh-sp310.ppd",
      1200, 600, 128, 0, 0, RICOH_SUPPORT_IMPLEMENTED_UNVERIFIED, RICOH_SUPPORT_UNKNOWN,
      RICOH_FLAG_DUPLEX_AUTO_EXP },
    { 0x0000, 0x0000, "lenovo-lj2208", "LJ2208", RICOH_PROTO_LHPL, "rastertoricohlhpl", "ppd/ricoh-sp150.ppd",
      600, 600, 128, 128, 0, RICOH_SUPPORT_PROTOCOL_CANDIDATE, RICOH_SUPPORT_UNKNOWN,
      RICOH_FLAG_NONE },
    { 0x0000, 0x0000, "lenovo-m7208", "M7208", RICOH_PROTO_LHPL, "rastertoricohlhpl", "ppd/ricoh-sp150.ppd",
      600, 600, 128, 128, 0, RICOH_SUPPORT_PROTOCOL_CANDIDATE, RICOH_SUPPORT_UNKNOWN,
      RICOH_FLAG_NONE },
    { 0x0000, 0x0000, "lenovo-m7268", "M7268", RICOH_PROTO_LHPL, "rastertoricohlhpl", "ppd/ricoh-sp150.ppd",
      600, 600, 128, 128, 0, RICOH_SUPPORT_PROTOCOL_CANDIDATE, RICOH_SUPPORT_UNKNOWN,
      RICOH_FLAG_NONE },
    { 0x0000, 0x0000, "lenovo-m100d", "M100D", RICOH_PROTO_LHPL, "rastertoricohlhpl", "ppd/ricoh-sp150.ppd",
      600, 600, 128, 128, 0, RICOH_SUPPORT_PROTOCOL_CANDIDATE, RICOH_SUPPORT_UNKNOWN,
      RICOH_FLAG_NONE },
    { 0x0000, 0x0000, "lenovo-l100d", "L100D", RICOH_PROTO_LHPL, "rastertoricohlhpl", "ppd/ricoh-sp150.ppd",
      600, 600, 128, 128, 0, RICOH_SUPPORT_PROTOCOL_CANDIDATE, RICOH_SUPPORT_UNKNOWN,
      RICOH_FLAG_NONE },
};

static int contains_token_ci(const char *haystack, const char *needle)
{
    if (!haystack || !needle || !needle[0]) return 0;
    for (const char *h = haystack; *h; h++) {
        const char *hp = h;
        const char *np = needle;
        while (*hp && *np) {
            char hc = (char)tolower((unsigned char)*hp);
            char nc = (char)tolower((unsigned char)*np);
            /* Treat %20, '-', and ' ' as equivalent separators for URI matching */
            if (nc == ' ' && (hc == ' ' || hc == '-')) {
                hp++; np++; continue;
            }
            if (nc == ' ' && hp[0] == '%' && hp[1] == '2' && hp[2] == '0') {
                hp += 3; np++; continue;
            }
            if (hc != nc) break;
            hp++; np++;
        }
        if (*np == '\0') return 1;
    }
    return 0;
}

const ricoh_device_quirk_t *ricoh_quirks_table(size_t *count_out)
{
    if (count_out) *count_out = sizeof(k_quirks) / sizeof(k_quirks[0]);
    return k_quirks;
}

ricoh_match_result_t ricoh_match_device(uint16_t vid, uint16_t pid, const char *identity_str)
{
    size_t count = sizeof(k_quirks) / sizeof(k_quirks[0]);
    ricoh_match_result_t none = { NULL, "none", "No verified or candidate match in quirks table", 0, 1 };

    /* Pass 1: exact USB VID:PID match */
    if (vid != 0 && pid != 0) {
        for (size_t i = 0; i < count; i++) {
            if (k_quirks[i].vendor_id == vid && k_quirks[i].product_id == pid) {
                int verified = (k_quirks[i].print_status == RICOH_SUPPORT_VERIFIED);
                ricoh_match_result_t res = {
                    &k_quirks[i],
                    verified ? "high" : "medium",
                    "Exact USB VID:PID match",
                    verified,
                    !verified
                };
                return res;
            }
        }
    }

    /* Pass 2: exact model token match (preferring longer/more specific tokens such as SP 210SU before SP 210) */
    if (identity_str && identity_str[0]) {
        const ricoh_device_quirk_t *best = NULL;
        size_t best_len = 0;
        for (size_t i = 0; i < count; i++) {
            if (contains_token_ci(identity_str, k_quirks[i].match_token)) {
                size_t len = strlen(k_quirks[i].match_token);
                if (len > best_len) {
                    best = &k_quirks[i];
                    best_len = len;
                }
            }
        }
        if (best) {
            int verified = (best->print_status == RICOH_SUPPORT_VERIFIED);
            int candidate = (best->print_status == RICOH_SUPPORT_PROTOCOL_CANDIDATE);
            ricoh_match_result_t res = {
                best,
                verified ? "high" : (candidate ? "low" : "medium"),
                verified ? "Matched verified model token"
                         : (candidate ? "Matched protocol candidate token (unverified OEM)"
                                      : "Matched implemented-but-unverified model token"),
                verified,
                !verified
            };
            return res;
        }
    }

    return none;
}

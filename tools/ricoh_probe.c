/*
 * ricoh-probe — Read-only USB / device compatibility & protocol dry-run CLI.
 *
 * Uses libricohwire quirks matching and never sends print jobs to hardware.
 * Serial numbers are redacted by default (--sanitize).
 *
 * SPDX-License-Identifier: MIT
 */

#include "ricohwire.h"
#include "gdi/ricoh_gdi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_usage(const char *prog)
{
    fprintf(stderr,
            "Usage:\n"
            "  %s --list [--json] [--no-sanitize]\n"
            "  %s --lookup <model-or-uri> [--vid HEX] [--pid HEX] [--json]\n"
            "  %s --dry-run <ddst|gdi|lhpl> --output <file>\n",
            prog, prog, prog);
}

static void print_json_escaped(const char *s)
{
    putchar('"');
    for (; s && *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') {
            putchar('\\'); putchar((int)c);
        } else if (c == '\n') {
            fputs("\\n", stdout);
        } else if (c == '\r') {
            fputs("\\r", stdout);
        } else if (c == '\t') {
            fputs("\\t", stdout);
        } else if (c >= 0x20 && c <= 0x7e) {
            putchar((int)c);
        } else {
            printf("\\u%04x", c);
        }
    }
    putchar('"');
}

static int run_lookup(uint16_t vid, uint16_t pid, const char *identity, int json_out, int sanitize)
{
    char safe_id[512];
    if (sanitize) {
        ricoh_redact_serials(identity ? identity : "", safe_id, sizeof(safe_id));
    } else {
        snprintf(safe_id, sizeof(safe_id), "%s", identity ? identity : "");
    }

    ricoh_match_result_t m = ricoh_match_device(vid, pid, safe_id);
    if (json_out) {
        fputs("{\"query\":", stdout);
        print_json_escaped(safe_id);
        printf(",\"vid\":\"%04x\",\"pid\":\"%04x\",\"matched\":%s", vid, pid, m.quirk ? "true" : "false");
        if (m.quirk) {
            fputs(",\"model_id\":", stdout); print_json_escaped(m.quirk->model_id);
            fputs(",\"protocol\":", stdout); print_json_escaped(ricoh_proto_name(m.quirk->protocol));
            fputs(",\"filter\":", stdout); print_json_escaped(m.quirk->filter_name);
            fputs(",\"ppd\":", stdout); print_json_escaped(m.quirk->ppd_path);
            fputs(",\"print_status\":", stdout); print_json_escaped(ricoh_support_status_name(m.quirk->print_status));
            fputs(",\"scan_status\":", stdout); print_json_escaped(ricoh_support_status_name(m.quirk->scan_status));
        }
        fputs(",\"confidence\":", stdout); print_json_escaped(m.confidence);
        fputs(",\"reason\":", stdout); print_json_escaped(m.reason);
        printf(",\"safe_to_auto_install\":%s,\"requires_confirmation\":%s}\n",
               m.safe_to_auto_install ? "true" : "false",
               m.requires_confirmation ? "true" : "false");
    } else if (m.quirk) {
        printf("Model ID:      %s\n", m.quirk->model_id);
        printf("Protocol:      %s (%s)\n", ricoh_proto_name(m.quirk->protocol), m.quirk->filter_name);
        printf("PPD:           %s\n", m.quirk->ppd_path);
        printf("Print Status:  %s\n", ricoh_support_status_name(m.quirk->print_status));
        printf("Scan Status:   %s\n", ricoh_support_status_name(m.quirk->scan_status));
        printf("Confidence:    %s (%s)\n", m.confidence, m.reason);
        printf("Auto-install:  %s\n", m.safe_to_auto_install ? "safe" : "requires user confirmation");
    } else {
        printf("Model Status:  unknown\nReason:        %s\nAuto-install:  disabled\n", m.reason);
    }
    return 0;
}

static int run_list(int json_out)
{
    size_t count = 0;
    const ricoh_device_quirk_t *t = ricoh_quirks_table(&count);
    if (json_out) {
        putchar('[');
        for (size_t i = 0; i < count; i++) {
            if (i) putchar(',');
            fputs("{\"id\":", stdout); print_json_escaped(t[i].model_id);
            printf(",\"vid\":\"%04x\",\"pid\":\"%04x\",\"protocol\":", t[i].vendor_id, t[i].product_id);
            print_json_escaped(ricoh_proto_name(t[i].protocol));
            fputs(",\"print_status\":", stdout); print_json_escaped(ricoh_support_status_name(t[i].print_status));
            fputs(",\"scan_status\":", stdout); print_json_escaped(ricoh_support_status_name(t[i].scan_status));
            putchar('}');
        }
        puts("]");
    } else {
        for (size_t i = 0; i < count; i++) {
            printf("%-18s %04x:%04x  %-4s  print=%-22s scan=%s\n",
                   t[i].model_id, t[i].vendor_id, t[i].product_id,
                   ricoh_proto_name(t[i].protocol),
                   ricoh_support_status_name(t[i].print_status),
                   ricoh_support_status_name(t[i].scan_status));
        }
    }
    return 0;
}

static int run_dry_run(const char *proto, const char *output_path)
{
    if (!proto || !output_path || !output_path[0]) {
        fprintf(stderr, "ERROR: --dry-run requires protocol and --output <file>\n");
        return 1;
    }
    FILE *fp = fopen(output_path, "wb");
    if (!fp) {
        fprintf(stderr, "ERROR: cannot open output file\n");
        return 1;
    }

    if (strcmp(proto, "lhpl") == 0) {
        uint8_t sj[64], ep[64];
        const char *hdr = "\x1b%-12345X@PJL JOB NAME=DRYRUN\r\n@PJL ENTER LANGUAGE=LHPL\r\n";
        const char *trl = "@PJL EOJ\r\n\x1b%-12345X\r\n";
        ricoh_lhpl_build_sj(sj, 1);
        ricoh_lhpl_build_ep(ep);
        fwrite(hdr, 1, strlen(hdr), fp);
        fwrite(sj, 1, sizeof(sj), fp);
        fwrite(ep, 1, sizeof(ep), fp);
        fwrite(trl, 1, strlen(trl), fp);
    } else if (strcmp(proto, "gdi") == 0) {
        uint8_t job[RICOH_GDI_JOB_SIZE];
        uint8_t setup[RICOH_GDI_SETUP_SIZE];
        ricoh_gdi_job_params jp = { .copies = 1, .toner_save = 0, .edge_smoothing = 0, .collate = 0, .title = "dry-run" };
        if (!ricoh_gdi_make_job(job, &jp)) {
            fclose(fp);
            return 1;
        }
        ricoh_gdi_make_setup(setup);
        fwrite(job, 1, sizeof(job), fp);
        fwrite(setup, 1, sizeof(setup), fp);
        fwrite(ricoh_gdi_job_end, 1, sizeof(ricoh_gdi_job_end), fp);
    } else if (strcmp(proto, "ddst") == 0) {
        const char *sample =
            "\x1b%-12345X@PJL\r\n"
            "@PJL SET FILENAME=dryrun\r\n"
            "@PJL SET COMPRESS=JBIG\r\n"
            "@PJL SET PAGESTATUS=START\r\n"
            "@PJL SET COPIES=1\r\n"
            "@PJL SET MEDIASOURCE=TRAY1\r\n"
            "@PJL SET DUPLEX=OFF\r\n"
            "@PJL EOJ\r\n\x1b%-12345X\r\n";
        fwrite(sample, 1, strlen(sample), fp);
    } else {
        fclose(fp);
        fprintf(stderr, "ERROR: unsupported protocol '%s' (expected ddst, gdi, or lhpl)\n", proto);
        return 1;
    }

    int ok = (fflush(fp) == 0 && !ferror(fp));
    fclose(fp);
    if (ok) {
        printf("[OK] Wrote %s dry-run header frame to %s (no hardware contacted)\n", proto, output_path);
        return 0;
    }
    return 1;
}

int main(int argc, char **argv)
{
    int json_out = 0;
    int sanitize = 1;
    int do_list = 0;
    const char *lookup = NULL;
    const char *dry_run_proto = NULL;
    const char *output_path = NULL;
    uint16_t vid = 0, pid = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--json") == 0) {
            json_out = 1;
        } else if (strcmp(argv[i], "--no-sanitize") == 0) {
            sanitize = 0;
        } else if (strcmp(argv[i], "--sanitize") == 0) {
            sanitize = 1;
        } else if (strcmp(argv[i], "--list") == 0) {
            do_list = 1;
        } else if (strcmp(argv[i], "--lookup") == 0 && i + 1 < argc) {
            lookup = argv[++i];
        } else if (strcmp(argv[i], "--vid") == 0 && i + 1 < argc) {
            vid = (uint16_t)strtoul(argv[++i], NULL, 16);
        } else if (strcmp(argv[i], "--pid") == 0 && i + 1 < argc) {
            pid = (uint16_t)strtoul(argv[++i], NULL, 16);
        } else if (strcmp(argv[i], "--dry-run") == 0 && i + 1 < argc) {
            dry_run_proto = argv[++i];
        } else if (strcmp(argv[i], "--output") == 0 && i + 1 < argc) {
            output_path = argv[++i];
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            return 0;
        } else {
            fprintf(stderr, "ERROR: unknown or incomplete option: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    if (dry_run_proto) return run_dry_run(dry_run_proto, output_path);
    if (lookup || vid || pid) return run_lookup(vid, pid, lookup, json_out, sanitize);
    if (do_list || argc == 1) return run_list(json_out);
    print_usage(argv[0]);
    return 1;
}

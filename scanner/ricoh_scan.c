/*
 * Thin command-line adapter for the reusable Ricoh scanner library.
 *
 * Signal handlers only request cancellation.  Device stop, drain, halt
 * clearing, reset, temporary-file cleanup, and atomic output are all handled
 * by normal library control flow.
 */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ricoh_runtime.h"
#include "ricoh_scanner.h"
#include "ricoh_usb_scanner.h"

typedef struct {
    int json;
    int verbose;
    int last_percent;
    RicohScanState last_state;
} CliProgress;

static volatile sig_atomic_t cancellation_requested;

static void request_cancellation(int signal_number)
{
    (void)signal_number;
    cancellation_requested = 1;
}

static int should_cancel(void *context)
{
    (void)context;
    return cancellation_requested != 0;
}

static void report_progress(void *context,
                            const RicohScanProgress *progress)
{
    CliProgress *cli = context;
    int percent = progress->total
                      ? (int)(progress->completed * 100 / progress->total)
                      : 0;

    if (cli->json) {
        fprintf(stdout,
                "{\"type\":\"scan-progress\",\"state\":\"%s\","
                "\"completed\":%zu,\"total\":%zu,"
                "\"rowsCompleted\":%u,\"rowsTotal\":%u}\n",
                ricoh_scan_state_string(progress->state),
                progress->completed, progress->total,
                progress->rows_completed, progress->rows_total);
        fflush(stdout);
        return;
    }
    if (progress->state == RICOH_SCAN_STATE_SCANNING &&
        percent != cli->last_percent) {
        fprintf(stderr, "\rScanning: %d%%", percent);
        fflush(stderr);
        cli->last_percent = percent;
    } else if (progress->state == RICOH_SCAN_STATE_FINALIZING &&
               percent != cli->last_percent) {
        fprintf(stderr, "\rFinalizing: %d%%", percent);
        fflush(stderr);
        cli->last_percent = percent;
    } else if (cli->verbose && progress->state != cli->last_state) {
        fprintf(stderr, "State: %s\n",
                ricoh_scan_state_string(progress->state));
    }
    cli->last_state = progress->state;
}

static void install_signal_handlers(void)
{
    struct sigaction action;

    memset(&action, 0, sizeof(action));
    action.sa_handler = request_cancellation;
    sigemptyset(&action.sa_mask);
    (void)sigaction(SIGINT, &action, NULL);
    (void)sigaction(SIGTERM, &action, NULL);
}

static void usage(const char *program)
{
    fprintf(stderr,
            "Ricoh SP 210SU scanner tool\n"
            "Usage: %s <command> [options]\n\n"
            "Commands:\n"
            "  status              probe scanner readiness\n"
            "  scan                scan the flatbed\n"
            "  reset               stop, drain, clear halts, and recover\n\n"
            "Scan options:\n"
            "  --res 300|600       resolution (default 300)\n"
            "  --mode gray|color   mode (default gray)\n"
            "  -o FILE             required atomic PGM/PPM output\n"
            "  --stdout-unsafe     expert raw stream to stdout after acquire\n"
            "  --progress-json     structured progress on stdout; requires -o\n"
            "  -v                  state diagnostics (never scan contents)\n",
            program);
}

static int exit_code(RicohResultCode code)
{
    if (code == RICOH_RESULT_OK)
        return 0;
    if (code == RICOH_RESULT_BUSY)
        return 3;
    if (code == RICOH_RESULT_CANCELLED)
        return 130;
    return 1;
}

static void report_result(const RicohScanResult *result, int json)
{
    if (json) {
        fprintf(stdout,
                "{\"type\":\"scan-result\",\"code\":\"%s\","
                "\"state\":\"%s\",\"received\":%zu,\"expected\":%zu,"
                "\"recoveryAttempted\":%s,\"recoverySucceeded\":%s}\n",
                ricoh_result_string(result->code),
                ricoh_scan_state_string(result->state),
                result->received_bytes, result->layout.raw_bytes,
                result->recovery_attempted ? "true" : "false",
                result->recovery_succeeded ? "true" : "false");
        fflush(stdout);
    } else if (result->code == RICOH_RESULT_OK) {
        fprintf(stderr, "\nScan complete.\n");
    } else {
        fprintf(stderr, "\nScan failed (%s): %s.\n",
                ricoh_scan_state_string(result->state),
                ricoh_result_string(result->code));
        if (result->code == RICOH_RESULT_BUSY)
            fprintf(stderr,
                    "The device is in use by scanning, AirScan, or printing; "
                    "retry after that operation finishes.\n");
    }
}

int main(int argc, char **argv)
{
    const char *command;
    const char *output_path = NULL;
    RicohScanRequest request = { 300, RICOH_SCAN_GRAY };
    RicohUsbScanner usb;
    RicohDeviceLock device_lock;
    RicohFileSink file_sink;
    RicohScanner scanner;
    RicohScanResult result;
    RicohResultCode code;
    CliProgress progress;
    int progress_json = 0;
    int verbose = 0;
    int stdout_unsafe = 0;

    if (argc < 2) {
        usage(argv[0]);
        return 2;
    }
    command = argv[1];
    for (int argument = 2; argument < argc; argument++) {
        if (!strcmp(argv[argument], "--res") && argument + 1 < argc) {
            const char *value = argv[++argument];
            if (!strcmp(value, "300"))
                request.dpi = 300;
            else if (!strcmp(value, "600"))
                request.dpi = 600;
            else {
                fprintf(stderr, "ERROR: --res must be 300 or 600\n");
                return 2;
            }
        } else if (!strcmp(argv[argument], "--mode") &&
                   argument + 1 < argc) {
            const char *value = argv[++argument];
            if (!strcmp(value, "gray"))
                request.mode = RICOH_SCAN_GRAY;
            else if (!strcmp(value, "color"))
                request.mode = RICOH_SCAN_COLOR;
            else {
                fprintf(stderr,
                        "ERROR: --mode must be gray or color\n");
                return 2;
            }
        } else if (!strcmp(argv[argument], "-o") &&
                   argument + 1 < argc) {
            output_path = argv[++argument];
        } else if (!strcmp(argv[argument], "--progress-json")) {
            progress_json = 1;
        } else if (!strcmp(argv[argument], "--stdout-unsafe")) {
            stdout_unsafe = 1;
        } else if (!strcmp(argv[argument], "-v")) {
            verbose = 1;
        } else {
            usage(argv[0]);
            return 2;
        }
    }
    if (strcmp(command, "status") && strcmp(command, "scan") &&
        strcmp(command, "reset")) {
        usage(argv[0]);
        return 2;
    }
    if (!strcmp(command, "scan") && !output_path && !stdout_unsafe) {
        fprintf(stderr,
                "ERROR: scan requires -o FILE for atomic output\n"
                "Use --stdout-unsafe only for an expert non-atomic stream.\n");
        return 2;
    }
    if (output_path && !strcmp(output_path, "-") && !stdout_unsafe) {
        fprintf(stderr,
                "ERROR: '-' stdout output requires --stdout-unsafe\n");
        return 2;
    }
    if (progress_json && (!output_path || !strcmp(output_path, "-"))) {
        fprintf(stderr,
                "ERROR: --progress-json requires file output with -o\n");
        return 2;
    }

    memset(&progress, 0, sizeof(progress));
    progress.json = progress_json;
    progress.verbose = verbose;
    progress.last_percent = -1;
    ricoh_device_lock_init(&device_lock);
    code = ricoh_usb_scanner_init(&usb);
    if (code != RICOH_RESULT_OK) {
        fprintf(stderr, "Scanner initialization failed: %s.\n",
                ricoh_result_string(code));
        return exit_code(code);
    }
    memset(&scanner, 0, sizeof(scanner));
    scanner.transport = ricoh_usb_scanner_ops(&usb);
    scanner.lock = ricoh_device_lock_ops(&device_lock);
    scanner.callbacks.context = &progress;
    scanner.callbacks.should_cancel = should_cancel;
    scanner.callbacks.progress = report_progress;
    scanner.lock_timeout_ms = 2000;
    scanner.max_idle_reads = 3;
    ricoh_usb_scanner_set_cancel(&usb, should_cancel, NULL);
    install_signal_handlers();

    if (!strcmp(command, "status")) {
        char status_text[512];

        result = ricoh_scanner_probe(&scanner);
        if (progress_json)
            ricoh_format_status_json(&result, status_text,
                                     sizeof(status_text));
        else
            ricoh_format_status_text(&result, status_text,
                                     sizeof(status_text));
        if (result.code == RICOH_RESULT_OK)
            fprintf(stdout, "%s\n", status_text);
        else
            fprintf(stderr, "%s\n", status_text);
    } else if (!strcmp(command, "reset")) {
        result = ricoh_scanner_recover(&scanner);
        if (result.code == RICOH_RESULT_OK)
            fprintf(stdout, "Ricoh scanner recovery: complete\n");
        else
            fprintf(stderr, "Ricoh scanner recovery: %s\n",
                    ricoh_result_string(result.code));
    } else {
        code = stdout_unsafe && (!output_path || !strcmp(output_path, "-"))
                   ? ricoh_file_sink_init_stdout_unsafe(&file_sink)
                   : ricoh_file_sink_init(&file_sink, output_path);
        if (code != RICOH_RESULT_OK) {
            ricoh_usb_scanner_destroy(&usb);
            ricoh_device_lock_destroy(&device_lock);
            fprintf(stderr, "Output selection is invalid.\n");
            return exit_code(code);
        }
        scanner.sink = ricoh_file_sink_ops(&file_sink);
        result = ricoh_scanner_scan(&scanner, &request);
        report_result(&result, progress_json);
        ricoh_file_sink_destroy(&file_sink);
    }

    ricoh_usb_scanner_destroy(&usb);
    ricoh_device_lock_destroy(&device_lock);
    return exit_code(result.code);
}

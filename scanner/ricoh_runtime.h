#ifndef RICOH_RUNTIME_H
#define RICOH_RUNTIME_H

#include <limits.h>

#include "ricoh_scanner.h"

typedef struct {
    int raw_fd;
    int output_fd;
    int to_stdout;
    int committed;
    char destination[PATH_MAX];
    char temporary_output[PATH_MAX];
} RicohFileSink;

RicohResultCode ricoh_file_sink_init(RicohFileSink *sink,
                                     const char *destination);
RicohResultCode ricoh_file_sink_init_stdout_unsafe(RicohFileSink *sink);
RicohScanSinkOps ricoh_file_sink_ops(RicohFileSink *sink);
void ricoh_file_sink_destroy(RicohFileSink *sink);

typedef struct {
    int fd;
} RicohDeviceLock;

void ricoh_device_lock_init(RicohDeviceLock *lock);
RicohLockOps ricoh_device_lock_ops(RicohDeviceLock *lock);
void ricoh_device_lock_destroy(RicohDeviceLock *lock);
void ricoh_device_lock_set_legacy_busy_check(int (*is_busy)(void *context),
                                             void *context);
int ricoh_legacy_cups_jobs_active(void *context);
int ricoh_legacy_cups_path_enabled(void);

#endif

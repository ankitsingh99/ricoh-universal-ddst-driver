#include "ricoh_runtime.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif

#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif

#define RICOH_LOCK_PATH "/tmp/com.ricoh.sp210su.device.lock"

static int (*legacy_busy_check)(void *context);
static void *legacy_busy_context;

static RicohResultCode io_error(int output)
{
    if (errno == ENOSPC || errno == EDQUOT)
        return RICOH_RESULT_DISK_FULL;
    return output ? RICOH_RESULT_OUTPUT_IO : RICOH_RESULT_TEMP_IO;
}

static void set_close_on_exec(int fd)
{
    int flags = fcntl(fd, F_GETFD);

    if (flags >= 0)
        (void)fcntl(fd, F_SETFD, flags | FD_CLOEXEC);
}

static int write_all(int fd, const uint8_t *data, size_t length)
{
    while (length > 0) {
        ssize_t written = write(fd, data, length);

        if (written < 0 && errno == EINTR)
            continue;
        if (written <= 0) {
            if (written == 0)
                errno = EIO;
            return 0;
        }
        data += written;
        length -= (size_t)written;
    }
    return 1;
}

static int read_all_at(int fd, size_t offset, uint8_t *data, size_t length)
{
    while (length > 0) {
        ssize_t received = pread(fd, data, length, (off_t)offset);

        if (received < 0 && errno == EINTR)
            continue;
        if (received <= 0) {
            if (received == 0)
                errno = EIO;
            return 0;
        }
        data += received;
        offset += (size_t)received;
        length -= (size_t)received;
    }
    return 1;
}

static void close_fd(int *fd)
{
    if (*fd >= 0) {
        while (close(*fd) < 0 && errno == EINTR)
            ;
        *fd = -1;
    }
}

static void file_sink_abort(void *context)
{
    RicohFileSink *sink = context;

    if (!sink)
        return;
    close_fd(&sink->raw_fd);
    if (!sink->to_stdout)
        close_fd(&sink->output_fd);
    else
        sink->output_fd = -1;
    if (!sink->committed && sink->temporary_output[0])
        (void)unlink(sink->temporary_output);
    sink->temporary_output[0] = '\0';
}

static RicohResultCode file_sink_begin(void *context,
                                       const RicohScanLayout *layout)
{
    RicohFileSink *sink = context;
    char raw_template[] = "/tmp/ricoh-scan-raw-XXXXXX";

    if (!sink || !layout || layout->raw_bytes == 0 ||
        layout->output_bytes == 0)
        return RICOH_RESULT_INVALID_LAYOUT;
    file_sink_abort(sink);
    sink->committed = 0;
    sink->raw_fd = mkstemp(raw_template);
    if (sink->raw_fd < 0)
        return io_error(0);
    set_close_on_exec(sink->raw_fd);
    if (fchmod(sink->raw_fd, S_IRUSR | S_IWUSR) < 0 ||
        unlink(raw_template) < 0) {
        RicohResultCode code = io_error(0);
        close_fd(&sink->raw_fd);
        (void)unlink(raw_template);
        return code;
    }

    if (sink->to_stdout) {
        sink->output_fd = STDOUT_FILENO;
        return RICOH_RESULT_OK;
    }

    {
        char directory[PATH_MAX];
        char *slash;
        int length;

        if (strlen(sink->destination) >= sizeof(directory)) {
            close_fd(&sink->raw_fd);
            return RICOH_RESULT_OUTPUT_IO;
        }
        strcpy(directory, sink->destination);
        slash = strrchr(directory, '/');
        if (!slash) {
            strcpy(directory, ".");
        } else if (slash == directory) {
            directory[1] = '\0';
        } else {
            *slash = '\0';
        }
        length = snprintf(sink->temporary_output,
                          sizeof(sink->temporary_output),
                          "%s/.ricoh-scan-XXXXXX", directory);
        if (length < 0 ||
            (size_t)length >= sizeof(sink->temporary_output)) {
            close_fd(&sink->raw_fd);
            sink->temporary_output[0] = '\0';
            return RICOH_RESULT_OUTPUT_IO;
        }
    }

    sink->output_fd = mkstemp(sink->temporary_output);
    if (sink->output_fd < 0) {
        RicohResultCode code = io_error(1);
        close_fd(&sink->raw_fd);
        sink->temporary_output[0] = '\0';
        return code;
    }
    set_close_on_exec(sink->output_fd);
    if (fchmod(sink->output_fd, S_IRUSR | S_IWUSR) < 0) {
        RicohResultCode code = io_error(1);
        file_sink_abort(sink);
        return code;
    }
    return RICOH_RESULT_OK;
}

static RicohResultCode file_sink_write_raw(void *context,
                                           const uint8_t *data,
                                           size_t length)
{
    RicohFileSink *sink = context;

    if (!sink || sink->raw_fd < 0 || (!data && length))
        return RICOH_RESULT_TEMP_IO;
    return write_all(sink->raw_fd, data, length)
               ? RICOH_RESULT_OK
               : io_error(0);
}

static RicohResultCode file_sink_read_raw_at(void *context, size_t offset,
                                             uint8_t *data, size_t length)
{
    RicohFileSink *sink = context;

    if (!sink || sink->raw_fd < 0 || (!data && length))
        return RICOH_RESULT_TEMP_IO;
    return read_all_at(sink->raw_fd, offset, data, length)
               ? RICOH_RESULT_OK
               : io_error(0);
}

static RicohResultCode file_sink_write_output(void *context,
                                              const uint8_t *data,
                                              size_t length)
{
    RicohFileSink *sink = context;

    if (!sink || sink->output_fd < 0 || (!data && length))
        return RICOH_RESULT_OUTPUT_IO;
    return write_all(sink->output_fd, data, length)
               ? RICOH_RESULT_OK
               : io_error(1);
}

static RicohResultCode file_sink_commit(void *context)
{
    RicohFileSink *sink = context;

    if (!sink || sink->output_fd < 0)
        return RICOH_RESULT_OUTPUT_IO;
    if (sink->to_stdout) {
        if (fflush(stdout) != 0)
            return io_error(1);
        sink->output_fd = -1;
        close_fd(&sink->raw_fd);
        sink->committed = 1;
        return RICOH_RESULT_OK;
    }
    if (fsync(sink->output_fd) < 0)
        return io_error(1);
    close_fd(&sink->output_fd);
    if (rename(sink->temporary_output, sink->destination) < 0)
        return io_error(1);
    sink->temporary_output[0] = '\0';
    close_fd(&sink->raw_fd);
    sink->committed = 1;
    return RICOH_RESULT_OK;
}

RicohResultCode ricoh_file_sink_init(RicohFileSink *sink,
                                     const char *destination)
{
    size_t length;

    if (!sink)
        return RICOH_RESULT_INVALID_ARGUMENT;
    memset(sink, 0, sizeof(*sink));
    sink->raw_fd = -1;
    sink->output_fd = -1;
    if (!destination || !strcmp(destination, "-"))
        return RICOH_RESULT_INVALID_ARGUMENT;
    length = strlen(destination);
    if (length == 0 || length >= sizeof(sink->destination))
        return RICOH_RESULT_INVALID_ARGUMENT;
    memcpy(sink->destination, destination, length + 1);
    return RICOH_RESULT_OK;
}

RicohResultCode ricoh_file_sink_init_stdout_unsafe(RicohFileSink *sink)
{
    if (!sink)
        return RICOH_RESULT_INVALID_ARGUMENT;
    memset(sink, 0, sizeof(*sink));
    sink->raw_fd = -1;
    sink->output_fd = -1;
    sink->to_stdout = 1;
    return RICOH_RESULT_OK;
}

RicohScanSinkOps ricoh_file_sink_ops(RicohFileSink *sink)
{
    RicohScanSinkOps ops;

    memset(&ops, 0, sizeof(ops));
    ops.context = sink;
    ops.begin = file_sink_begin;
    ops.write_raw = file_sink_write_raw;
    ops.read_raw_at = file_sink_read_raw_at;
    ops.write_output = file_sink_write_output;
    ops.commit = file_sink_commit;
    ops.abort = file_sink_abort;
    return ops;
}

void ricoh_file_sink_destroy(RicohFileSink *sink)
{
    file_sink_abort(sink);
}

void ricoh_device_lock_init(RicohDeviceLock *lock)
{
    if (lock)
        lock->fd = -1;
}

static void build_lock_path(char *buf, size_t buf_size)
{
    const char *runtime_dir = getenv("XDG_RUNTIME_DIR");
    if (runtime_dir && runtime_dir[0] == '/') {
        int n = snprintf(buf, buf_size, "%s/com.ricoh.sp210su.device.lock", runtime_dir);
        if (n > 0 && (size_t)n < buf_size)
            return;
    }
    snprintf(buf, buf_size, "/tmp/com.ricoh.sp210su.%lu.lock", (unsigned long)getuid());
}

static RicohResultCode device_lock_acquire(void *context,
                                           unsigned timeout_ms)
{
    RicohDeviceLock *lock = context;
    unsigned waited_ms = 0;
    struct stat status;
    char lock_path[PATH_MAX];

    if (!lock || lock->fd >= 0)
        return RICOH_RESULT_INVALID_ARGUMENT;
    if (ricoh_legacy_cups_path_enabled() &&
        ((legacy_busy_check && legacy_busy_check(legacy_busy_context)) ||
         (!legacy_busy_check && ricoh_legacy_cups_jobs_active(NULL))))
        return RICOH_RESULT_BUSY;
    build_lock_path(lock_path, sizeof(lock_path));
    lock->fd = open(lock_path,
                    O_RDONLY | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (lock->fd < 0)
        return errno == EACCES ? RICOH_RESULT_ACCESS_DENIED
                              : RICOH_RESULT_BUSY;
    if (fstat(lock->fd, &status) < 0 || !S_ISREG(status.st_mode) ||
        status.st_nlink != 1) {
        close_fd(&lock->fd);
        return RICOH_RESULT_BUSY;
    }

    for (;;) {
        if (flock(lock->fd, LOCK_EX | LOCK_NB) == 0)
            return RICOH_RESULT_OK;
        if (errno != EWOULDBLOCK && errno != EAGAIN && errno != EINTR) {
            close_fd(&lock->fd);
            return RICOH_RESULT_BUSY;
        }
        if (waited_ms >= timeout_ms) {
            close_fd(&lock->fd);
            return RICOH_RESULT_BUSY;
        }
        {
            struct timespec delay = { 0, 10 * 1000 * 1000 };
            (void)nanosleep(&delay, NULL);
        }
        waited_ms += 10;
    }
}

static void device_lock_release(void *context)
{
    RicohDeviceLock *lock = context;

    if (!lock || lock->fd < 0)
        return;
    (void)flock(lock->fd, LOCK_UN);
    close_fd(&lock->fd);
}

RicohLockOps ricoh_device_lock_ops(RicohDeviceLock *lock)
{
    RicohLockOps ops;

    memset(&ops, 0, sizeof(ops));
    ops.context = lock;
    ops.acquire = device_lock_acquire;
    ops.release = device_lock_release;
    return ops;
}

void ricoh_device_lock_destroy(RicohDeviceLock *lock)
{
    device_lock_release(lock);
}

void ricoh_device_lock_set_legacy_busy_check(int (*is_busy)(void *context),
                                             void *context)
{
    legacy_busy_check = is_busy;
    legacy_busy_context = context;
}

int ricoh_legacy_cups_path_enabled(void)
{
    return 0;
}

int ricoh_legacy_cups_jobs_active(void *context)
{
    (void)context;
    return 0;
}

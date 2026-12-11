#include <assert.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ricoh_runtime.h"

static size_t directory_entry_count(const char *path)
{
    DIR *directory = opendir(path);
    struct dirent *entry;
    size_t count = 0;

    assert(directory);
    while ((entry = readdir(directory)) != NULL)
        if (strcmp(entry->d_name, ".") && strcmp(entry->d_name, ".."))
            count++;
    closedir(directory);
    return count;
}

static void test_file_sink_commits_atomically_and_reads_raw_by_position(void)
{
    char directory[] = "/tmp/ricoh-runtime-XXXXXX";
    char destination[512];
    RicohFileSink sink;
    RicohScanSinkOps ops;
    RicohScanLayout layout = {
        .dpi = 300,
        .mode = RICOH_SCAN_GRAY,
        .width = 3,
        .height = 2,
        .raw_stride = 5,
        .channels = 1,
        .raw_bytes = 10,
        .output_bytes = 6,
    };
    const uint8_t raw[] = { 1, 2, 3, 90, 91, 4, 5, 6, 92, 93 };
    uint8_t row[5];
    uint8_t result[64];
    int fd;
    ssize_t length;

    assert(mkdtemp(directory));
    snprintf(destination, sizeof(destination), "%s/output.pgm", directory);
    assert(ricoh_file_sink_init(&sink, destination) == RICOH_RESULT_OK);
    ops = ricoh_file_sink_ops(&sink);
    assert(ops.begin(ops.context, &layout) == RICOH_RESULT_OK);
    assert(directory_entry_count(directory) == 1);
    assert(ops.write_raw(ops.context, raw, sizeof(raw)) == RICOH_RESULT_OK);
    assert(ops.read_raw_at(ops.context, 5, row, sizeof(row)) ==
           RICOH_RESULT_OK);
    assert(memcmp(row, raw + 5, sizeof(row)) == 0);
    assert(ops.write_output(ops.context, (const uint8_t *)"header", 6) ==
           RICOH_RESULT_OK);
    assert(ops.write_output(ops.context, (const uint8_t *)"pixels", 6) ==
           RICOH_RESULT_OK);
    fd = open(destination, O_RDONLY);
    assert(fd < 0 && errno == ENOENT);
    assert(ops.commit(ops.context) == RICOH_RESULT_OK);
    assert(directory_entry_count(directory) == 1);

    fd = open(destination, O_RDONLY);
    assert(fd >= 0);
    length = read(fd, result, sizeof(result));
    assert(length == 12);
    assert(memcmp(result, "headerpixels", 12) == 0);
    close(fd);
    ricoh_file_sink_destroy(&sink);
    assert(unlink(destination) == 0);
    assert(rmdir(directory) == 0);
}

static void test_file_sink_abort_removes_every_partial(void)
{
    char directory[] = "/tmp/ricoh-runtime-abort-XXXXXX";
    char destination[512];
    RicohFileSink sink;
    RicohScanSinkOps ops;
    RicohScanLayout layout = {
        .dpi = 300,
        .mode = RICOH_SCAN_GRAY,
        .width = 1,
        .height = 1,
        .raw_stride = 1,
        .channels = 1,
        .raw_bytes = 1,
        .output_bytes = 1,
    };

    assert(mkdtemp(directory));
    snprintf(destination, sizeof(destination), "%s/output.pgm", directory);
    assert(ricoh_file_sink_init(&sink, destination) == RICOH_RESULT_OK);
    ops = ricoh_file_sink_ops(&sink);
    assert(ops.begin(ops.context, &layout) == RICOH_RESULT_OK);
    assert(ops.write_raw(ops.context, (const uint8_t *)"x", 1) ==
           RICOH_RESULT_OK);
    assert(ops.write_output(ops.context, (const uint8_t *)"partial", 7) ==
           RICOH_RESULT_OK);
    ops.abort(ops.context);
    assert(access(destination, F_OK) != 0);
    assert(directory_entry_count(directory) == 0);
    ricoh_file_sink_destroy(&sink);
    assert(rmdir(directory) == 0);
}

static void test_file_sink_rejects_unusable_destination_without_artifacts(void)
{
    RicohFileSink sink;
    RicohScanSinkOps ops;
    RicohScanLayout layout = {
        .dpi = 300,
        .mode = RICOH_SCAN_GRAY,
        .width = 1,
        .height = 1,
        .raw_stride = 1,
        .channels = 1,
        .raw_bytes = 1,
        .output_bytes = 1,
    };

    assert(ricoh_file_sink_init(
               &sink, "/definitely/not/a/real/directory/output.pgm") ==
           RICOH_RESULT_OK);
    ops = ricoh_file_sink_ops(&sink);
    assert(ops.begin(ops.context, &layout) == RICOH_RESULT_OUTPUT_IO);
    ops.abort(ops.context);
    ricoh_file_sink_destroy(&sink);
}

static void test_short_temp_read_is_not_misreported_from_stale_errno(void)
{
    RicohFileSink sink;
    RicohScanSinkOps ops;
    RicohScanLayout layout = {
        .dpi = 300,
        .mode = RICOH_SCAN_GRAY,
        .width = 1,
        .height = 1,
        .raw_stride = 1,
        .channels = 1,
        .raw_bytes = 1,
        .output_bytes = 1,
    };
    uint8_t byte;

    assert(ricoh_file_sink_init(&sink, "-") ==
           RICOH_RESULT_INVALID_ARGUMENT);
    assert(ricoh_file_sink_init_stdout_unsafe(&sink) == RICOH_RESULT_OK);
    ops = ricoh_file_sink_ops(&sink);
    assert(ops.begin(ops.context, &layout) == RICOH_RESULT_OK);
    assert(ops.write_raw(ops.context, (const uint8_t *)"x", 1) ==
           RICOH_RESULT_OK);
    errno = ENOSPC;
    assert(ops.read_raw_at(ops.context, 1, &byte, 1) ==
           RICOH_RESULT_TEMP_IO);
    ops.abort(ops.context);
    ricoh_file_sink_destroy(&sink);
}

static void test_file_sink_preserves_existing_destination_until_commit(void)
{
    char directory[] = "/tmp/ricoh-runtime-existing-XXXXXX";
    char destination[512];
    RicohFileSink sink;
    RicohScanSinkOps ops;
    RicohScanLayout layout = {
        .dpi = 300,
        .mode = RICOH_SCAN_GRAY,
        .width = 1,
        .height = 1,
        .raw_stride = 1,
        .channels = 1,
        .raw_bytes = 1,
        .output_bytes = 1,
    };
    int fd;
    char original[] = "keep-me";
    char result[16];
    ssize_t length;
    struct stat status;

    assert(mkdtemp(directory));
    snprintf(destination, sizeof(destination), "%s/output.pgm", directory);
    fd = open(destination, O_CREAT | O_WRONLY | O_TRUNC, 0644);
    assert(fd >= 0);
    assert(write(fd, original, sizeof(original) - 1) ==
           (ssize_t)(sizeof(original) - 1));
    close(fd);

    assert(ricoh_file_sink_init(&sink, destination) == RICOH_RESULT_OK);
    ops = ricoh_file_sink_ops(&sink);
    assert(ops.begin(ops.context, &layout) == RICOH_RESULT_OK);
    assert(ops.write_raw(ops.context, (const uint8_t *)"x", 1) ==
           RICOH_RESULT_OK);
    assert(ops.write_output(ops.context, (const uint8_t *)"partial", 7) ==
           RICOH_RESULT_OK);
    ops.abort(ops.context);

    fd = open(destination, O_RDONLY);
    assert(fd >= 0);
    length = read(fd, result, sizeof(result));
    assert(length == (ssize_t)(sizeof(original) - 1));
    assert(memcmp(result, original, sizeof(original) - 1) == 0);
    close(fd);

    assert(ops.begin(ops.context, &layout) == RICOH_RESULT_OK);
    assert(ops.write_raw(ops.context, (const uint8_t *)"y", 1) ==
           RICOH_RESULT_OK);
    assert(ops.write_output(ops.context, (const uint8_t *)"final", 5) ==
           RICOH_RESULT_OK);
    assert(ops.commit(ops.context) == RICOH_RESULT_OK);

    fd = open(destination, O_RDONLY);
    assert(fd >= 0);
    assert(fstat(fd, &status) == 0);
    assert((status.st_mode & 0777) == 0600);
    length = read(fd, result, sizeof(result));
    assert(length == 5);
    assert(memcmp(result, "final", 5) == 0);
    close(fd);
    ricoh_file_sink_destroy(&sink);
    assert(unlink(destination) == 0);
    assert(rmdir(directory) == 0);
}

static int fake_legacy_busy(void *context)
{
    return *(int *)context;
}

static void test_lock_ignores_legacy_cups_when_path_disabled(void)
{
    RicohDeviceLock lock;
    RicohLockOps ops;
    int busy = 1;

    assert(!ricoh_legacy_cups_path_enabled());
    ricoh_device_lock_set_legacy_busy_check(fake_legacy_busy, &busy);
    ricoh_device_lock_init(&lock);
    ops = ricoh_device_lock_ops(&lock);
    assert(ops.acquire(ops.context, 0) == RICOH_RESULT_OK);
    ops.release(ops.context);
    ricoh_device_lock_destroy(&lock);
    ricoh_device_lock_set_legacy_busy_check(NULL, NULL);
    assert(ricoh_legacy_cups_jobs_active(NULL) == 0);
}

static void test_advisory_lock_reports_bounded_busy_status(void)
{
    RicohDeviceLock first;
    RicohDeviceLock second;
    RicohLockOps first_ops;
    RicohLockOps second_ops;

    ricoh_device_lock_init(&first);
    ricoh_device_lock_init(&second);
    first_ops = ricoh_device_lock_ops(&first);
    second_ops = ricoh_device_lock_ops(&second);
    assert(first_ops.acquire(first_ops.context, 0) == RICOH_RESULT_OK);
    assert(second_ops.acquire(second_ops.context, 20) == RICOH_RESULT_BUSY);
    first_ops.release(first_ops.context);
    assert(second_ops.acquire(second_ops.context, 20) == RICOH_RESULT_OK);
    second_ops.release(second_ops.context);
    ricoh_device_lock_destroy(&first);
    ricoh_device_lock_destroy(&second);
}

int main(void)
{
    test_file_sink_commits_atomically_and_reads_raw_by_position();
    test_file_sink_abort_removes_every_partial();
    test_file_sink_rejects_unusable_destination_without_artifacts();
    test_short_temp_read_is_not_misreported_from_stale_errno();
    test_file_sink_preserves_existing_destination_until_commit();
    test_lock_ignores_legacy_cups_when_path_disabled();
    test_advisory_lock_reports_bounded_busy_status();
    puts("ricoh scanner runtime tests passed");
    return 0;
}

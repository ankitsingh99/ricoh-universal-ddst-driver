#ifndef RICOH_JOB_H
#define RICOH_JOB_H

#include "ricoh_error.h"
#include <stddef.h>
#include <stdint.h>

/*
 * Explicit print job lifecycle state machine (Section 4.7).
 *
 * Normal flow:
 *   CREATED -> VALIDATING -> QUEUED -> PROCESSING -> SENDING -> COMPLETED
 * Failure / ambiguous flows:
 *   - CANCELED (from CREATED..SENDING)
 *   - ABORTED (validation/compression/pre-send failure)
 *   - OUTCOME_UNKNOWN (disconnect/timeout AFTER at least 1 byte sent).
 *     Never auto-retry from OUTCOME_UNKNOWN to avoid duplicate printed pages.
 */
typedef enum {
    RICOH_JOB_CREATED = 0,
    RICOH_JOB_VALIDATING,
    RICOH_JOB_QUEUED,
    RICOH_JOB_PROCESSING,
    RICOH_JOB_SENDING,
    RICOH_JOB_COMPLETED,
    RICOH_JOB_CANCELED,
    RICOH_JOB_ABORTED,
    RICOH_JOB_OUTCOME_UNKNOWN
} ricoh_job_state_t;

typedef struct {
    uint64_t job_id;
    ricoh_job_state_t state;
    size_t bytes_sent;
    uint32_t pages_completed;
    ricoh_error_code_t last_error;
    int requires_manual_retry;
} ricoh_job_t;

void ricoh_job_init(ricoh_job_t *job, uint64_t job_id);
const char *ricoh_job_state_name(ricoh_job_state_t state);
int ricoh_job_transition(ricoh_job_t *job, ricoh_job_state_t next, ricoh_error_code_t err);
int ricoh_job_record_send_failure(ricoh_job_t *job, size_t bytes_sent_before_fail, ricoh_error_code_t err);
int ricoh_job_can_auto_retry(const ricoh_job_t *job);

#endif /* RICOH_JOB_H */

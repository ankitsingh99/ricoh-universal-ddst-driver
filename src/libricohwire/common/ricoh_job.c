#include "ricoh_job.h"

#include <string.h>

void ricoh_job_init(ricoh_job_t *job, uint64_t job_id)
{
    if (!job) return;
    memset(job, 0, sizeof(*job));
    job->job_id = job_id;
    job->state = RICOH_JOB_CREATED;
    job->last_error = RICOH_ERR_OK;
}

const char *ricoh_job_state_name(ricoh_job_state_t state)
{
    switch (state) {
    case RICOH_JOB_CREATED:         return "created";
    case RICOH_JOB_VALIDATING:      return "validating";
    case RICOH_JOB_QUEUED:          return "queued";
    case RICOH_JOB_PROCESSING:      return "processing";
    case RICOH_JOB_SENDING:         return "sending";
    case RICOH_JOB_COMPLETED:       return "completed";
    case RICOH_JOB_CANCELED:        return "canceled";
    case RICOH_JOB_ABORTED:         return "aborted";
    case RICOH_JOB_OUTCOME_UNKNOWN: return "outcome_unknown";
    default:                        return "unknown";
    }
}

static int valid_transition(ricoh_job_state_t cur, ricoh_job_state_t next)
{
    /* Terminal states cannot transition without explicit new job / manual reset */
    if (cur == RICOH_JOB_COMPLETED || cur == RICOH_JOB_CANCELED ||
        cur == RICOH_JOB_ABORTED || cur == RICOH_JOB_OUTCOME_UNKNOWN) {
        return 0;
    }
    if (next == RICOH_JOB_CANCELED) return 1;
    switch (cur) {
    case RICOH_JOB_CREATED:
        return next == RICOH_JOB_VALIDATING || next == RICOH_JOB_ABORTED;
    case RICOH_JOB_VALIDATING:
        return next == RICOH_JOB_QUEUED || next == RICOH_JOB_ABORTED;
    case RICOH_JOB_QUEUED:
        return next == RICOH_JOB_PROCESSING || next == RICOH_JOB_ABORTED;
    case RICOH_JOB_PROCESSING:
        return next == RICOH_JOB_SENDING || next == RICOH_JOB_ABORTED;
    case RICOH_JOB_SENDING:
        return next == RICOH_JOB_COMPLETED || next == RICOH_JOB_ABORTED ||
               next == RICOH_JOB_OUTCOME_UNKNOWN;
    default:
        return 0;
    }
}

int ricoh_job_transition(ricoh_job_t *job, ricoh_job_state_t next, ricoh_error_code_t err)
{
    if (!job || !valid_transition(job->state, next))
        return 0;
    job->state = next;
    job->last_error = err;
    if (next == RICOH_JOB_OUTCOME_UNKNOWN) {
        job->requires_manual_retry = 1;
    }
    return 1;
}

int ricoh_job_record_send_failure(ricoh_job_t *job, size_t bytes_sent_before_fail, ricoh_error_code_t err)
{
    if (!job || job->state != RICOH_JOB_SENDING)
        return 0;
    job->bytes_sent += bytes_sent_before_fail;
    if (job->bytes_sent > 0) {
        /* Ambiguous outcome: printer may already have received/printed data. */
        return ricoh_job_transition(job, RICOH_JOB_OUTCOME_UNKNOWN, err);
    }
    return ricoh_job_transition(job, RICOH_JOB_ABORTED, err);
}

int ricoh_job_can_auto_retry(const ricoh_job_t *job)
{
    if (!job) return 0;
    if (job->state == RICOH_JOB_OUTCOME_UNKNOWN || job->requires_manual_retry)
        return 0;
    if (job->state == RICOH_JOB_ABORTED && job->bytes_sent == 0)
        return 1;
    return 0;
}

#include "engine/prefab/loading/pf_post_spawn_jobs.h"

#include "engine/core/logger/logger.h"
#include "engine/utils/dynarray.h"

#include <stdlib.h>
#include <string.h>

/* `ctx` is a byte-copy of caller-provided context; pointee/referenced data is not copied. */
typedef struct {
    char label[64];
    pf_post_spawn_job_fn fn;
    void* ctx;
    size_t ctx_size;
    pf_post_spawn_job_opts_t opts;
    char last_reason[PF_POST_SPAWN_JOB_REASON_MAX];
    bool done;
    bool failed;
} pf_post_spawn_job_t;

static DA(pf_post_spawn_job_t) s_jobs;

void pf_post_spawn_jobs_init(void)
{
    DA_CLEAR(&s_jobs);
}

void pf_post_spawn_jobs_shutdown(void)
{
    pf_post_spawn_jobs_reset();
    DA_FREE(&s_jobs);
}

void pf_post_spawn_jobs_reset(void)
{
    for (size_t i = 0; i < s_jobs.size; ++i) {
        free(s_jobs.data[i].ctx);
        s_jobs.data[i].ctx = NULL;
    }
    DA_CLEAR(&s_jobs);
}

bool pf_post_spawn_jobs_enqueue(const char* label,
                                pf_post_spawn_job_fn fn,
                                const void* ctx,
                                size_t ctx_size)
{
    return pf_post_spawn_jobs_enqueue_ex(label, fn, ctx, ctx_size, PF_POST_SPAWN_JOB_OPTS_NONE);
}

bool pf_post_spawn_jobs_enqueue_ex(const char* label,
                                   pf_post_spawn_job_fn fn,
                                   const void* ctx,
                                   size_t ctx_size,
                                   pf_post_spawn_job_opts_t opts)
{
    if (!fn) return false;
    if (ctx_size > 0 && !ctx) return false;

    void* copied_ctx = NULL;
    if (ctx_size > 0) {
        copied_ctx = malloc(ctx_size);
        if (!copied_ctx) return false;
        memcpy(copied_ctx, ctx, ctx_size);
    }

    pf_post_spawn_job_t job = {
        .label = {0},
        .fn = fn,
        .ctx = copied_ctx,
        .ctx_size = ctx_size,
        .opts = opts,
        .last_reason = {0},
        .done = false,
        .failed = false
    };
    if (label && label[0] != '\0') {
        strncpy(job.label, label, sizeof(job.label) - 1);
        job.label[sizeof(job.label) - 1] = '\0';
    } else {
        strncpy(job.label, "post_spawn_job", sizeof(job.label) - 1);
    }

    if ((opts & PF_POST_SPAWN_JOB_OPTS_EAGER_EXEC) != 0u) {
        job.last_reason[0] = '\0';
        const pf_post_spawn_job_result_t eager =
            job.fn(job.ctx, job.last_reason, sizeof(job.last_reason));
        if (eager == PF_POST_SPAWN_JOB_DONE) {
            job.done = true;
        } else if (eager == PF_POST_SPAWN_JOB_FAILED) {
            job.failed = true;
        }
    }

    DA_APPEND(&s_jobs, job);
    return true;
}

void pf_post_spawn_jobs_run(int max_passes, pf_post_spawn_jobs_report_t* out_report)
{
    if (max_passes <= 0) max_passes = 1;

    pf_post_spawn_jobs_report_t report = {
        .queued = s_jobs.size,
        .done = 0,
        .failed = 0,
        .pending = 0,
        .passes = 0
    };

    for (int pass = 0; pass < max_passes; ++pass) {
        bool progressed = false;
        report.passes = pass + 1;

        for (size_t i = 0; i < s_jobs.size; ++i) {
            pf_post_spawn_job_t* job = &s_jobs.data[i];
            if (job->done || job->failed) continue;

            job->last_reason[0] = '\0';
            const pf_post_spawn_job_result_t r =
                job->fn(job->ctx, job->last_reason, sizeof(job->last_reason));
            if (r == PF_POST_SPAWN_JOB_DONE) {
                job->done = true;
                progressed = true;
            } else if (r == PF_POST_SPAWN_JOB_FAILED) {
                job->failed = true;
                progressed = true;
            }
        }

        bool any_pending = false;
        for (size_t i = 0; i < s_jobs.size; ++i) {
            const pf_post_spawn_job_t* job = &s_jobs.data[i];
            if (!job->done && !job->failed) {
                any_pending = true;
                break;
            }
        }

        if (!any_pending || !progressed) break;
    }

    for (size_t i = 0; i < s_jobs.size; ++i) {
        const pf_post_spawn_job_t* job = &s_jobs.data[i];
        if (job->done) report.done++;
        else if (job->failed) {
            report.failed++;
            LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
                 "post_spawn_job '%s' final failure%s%s",
                 job->label,
                 job->last_reason[0] ? ": " : "",
                 job->last_reason[0] ? job->last_reason : "");
        } else {
            report.pending++;
            LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
                 "post_spawn_job '%s' unresolved after %d passes%s%s",
                 job->label,
                 report.passes,
                 job->last_reason[0] ? ": " : "",
                 job->last_reason[0] ? job->last_reason : "");
        }
    }

    if (out_report) *out_report = report;
}

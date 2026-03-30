#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    PF_POST_SPAWN_JOB_DONE = 0,
    PF_POST_SPAWN_JOB_NOT_READY,
    PF_POST_SPAWN_JOB_FAILED
} pf_post_spawn_job_result_t;

#define PF_POST_SPAWN_JOB_REASON_MAX 160
typedef pf_post_spawn_job_result_t (*pf_post_spawn_job_fn)(void* ctx, char* out_reason, size_t out_reason_size);

typedef enum {
    PF_POST_SPAWN_JOB_OPTS_NONE       = 0u,
    PF_POST_SPAWN_JOB_OPTS_EAGER_EXEC = 1u << 0
} pf_post_spawn_job_opts_t;

typedef struct {
    size_t queued;
    size_t done;
    size_t failed;
    size_t pending;
    int passes;
} pf_post_spawn_jobs_report_t;

void pf_post_spawn_jobs_init(void);
void pf_post_spawn_jobs_shutdown(void);

/* Clears all queued jobs and frees their copied contexts. */
void pf_post_spawn_jobs_reset(void);

/* Queue a job with copied context bytes.
   NOTE: data at ctx is byte copied for ctx_size bytes, so no referenced data is copied */
bool pf_post_spawn_jobs_enqueue(const char* label,
                                pf_post_spawn_job_fn fn,
                                const void* ctx,
                                size_t ctx_size);

/* Extended enqueue with options (e.g. eager first attempt before queueing). */
bool pf_post_spawn_jobs_enqueue_ex(const char* label,
                                   pf_post_spawn_job_fn fn,
                                   const void* ctx,
                                   size_t ctx_size,
                                   pf_post_spawn_job_opts_t opts);

/* Runs queued jobs until all are done/failed, or no progress, or max_passes reached. */
void pf_post_spawn_jobs_run(int max_passes, pf_post_spawn_jobs_report_t* out_report);

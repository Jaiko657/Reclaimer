#include "engine/prefab/loading/pf_post_spawn_jobs.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char label[64];
    pf_post_spawn_job_fn fn;
    void* ctx;
    size_t ctx_size;
    pf_post_spawn_job_opts_t opts;
    bool queued;
} test_job_slot_t;

static bool g_enqueue_ok = true;
static bool g_run_eager = true;
static test_job_slot_t g_last_job = {0};

void test_pf_jobs_set_behavior(bool enqueue_ok, bool run_eager)
{
    g_enqueue_ok = enqueue_ok;
    g_run_eager = run_eager;
}

void test_pf_jobs_reset(void)
{
    free(g_last_job.ctx);
    g_last_job = (test_job_slot_t){0};
    g_enqueue_ok = true;
    g_run_eager = true;
}

bool test_pf_jobs_has_last(void)
{
    return g_last_job.queued;
}

pf_post_spawn_job_result_t test_pf_jobs_run_last(void)
{
    if (!g_last_job.queued || !g_last_job.fn) return PF_POST_SPAWN_JOB_FAILED;
    char reason[128] = {0};
    return g_last_job.fn(g_last_job.ctx, reason, sizeof(reason));
}

void pf_post_spawn_jobs_init(void) {}
void pf_post_spawn_jobs_shutdown(void) { test_pf_jobs_reset(); }
void pf_post_spawn_jobs_reset(void) { test_pf_jobs_reset(); }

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
    if (!g_enqueue_ok || !fn) return false;
    test_pf_jobs_reset();
    g_last_job.queued = true;
    g_last_job.fn = fn;
    g_last_job.opts = opts;
    g_last_job.ctx_size = ctx_size;
    if (label) {
        strncpy(g_last_job.label, label, sizeof(g_last_job.label) - 1);
    }
    if (ctx_size > 0 && ctx) {
        g_last_job.ctx = malloc(ctx_size);
        if (!g_last_job.ctx) return false;
        memcpy(g_last_job.ctx, ctx, ctx_size);
    }
    if (g_run_eager && (opts & PF_POST_SPAWN_JOB_OPTS_EAGER_EXEC) != 0u) {
        char reason[128] = {0};
        (void)g_last_job.fn(g_last_job.ctx, reason, sizeof(reason));
    }
    return true;
}

void pf_post_spawn_jobs_run(int max_passes, pf_post_spawn_jobs_report_t* out_report)
{
    (void)max_passes;
    if (out_report) {
        *out_report = (pf_post_spawn_jobs_report_t){0};
    }
}

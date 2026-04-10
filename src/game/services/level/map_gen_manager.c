#include "game/services/level/map_gen_manager.h"
#include "game/services/level/map_gen.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/core/logger/logger.h"
#include "engine/core/time/time.h"

#include <pthread.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define PATH_BUF_LEN MAP_GEN_JOB_PATH_MAX

typedef struct {
    map_gen_params_t params;
    int              history_idx;
    unsigned int     run_id;
} map_gen_job_t;

typedef struct {
    int   level_num;
    char  seed[17];
    char* tmx_data;
    int   history_idx;
    unsigned int run_id;
} map_gen_result_t;

typedef struct {
    int level_num;
    char seed[17];
    char path[PATH_BUF_LEN];
    map_gen_job_status_t status;
    double queued_ms;
    double started_ms;
    double finished_ms;
    double duration_ms;
    unsigned int run_id;
} map_gen_job_record_t;

typedef struct {
    char seed[17];
    int  ahead_count;
    int  consumed_up_to; // highest level number consumed so far
    int  next_to_queue;  // next level number to enqueue (not yet queued or already on disk)

    pthread_t       thread;
    pthread_mutex_t mutex;
    pthread_cond_t  work_cond;

    bool          has_pending_job;
    map_gen_job_t pending_job;

    bool             has_result; // worker finished; main thread writes file
    map_gen_result_t result;

    map_gen_job_record_t history[MAP_GEN_JOB_HISTORY_MAX];
    int history_count;
    int history_next;
    unsigned int run_id;

    bool run_active;
    bool thread_running;
    bool worker_busy; // true while worker holds the mutex doing/finishing a job
} map_gen_manager_t;

static map_gen_manager_t g_mgr;

static void build_path(char* buf, size_t buf_len, const char* seed, int level_num)
{
    snprintf(buf, buf_len, "assets/maps/level_%s_%02d.tmx", seed, level_num);
}

static bool file_exists(const char* path)
{
    return access(path, F_OK) == 0;
}

static double now_ms(void)
{
    return time_now() * 1000.0;
}

static void sanitize_seed(char out[17], const char* seed)
{
    int n = 0;
    for (const char* p = seed; p && *p && n < 16; ++p) {
        unsigned char ch = (unsigned char)*p;
        out[n++] = isalnum(ch) ? (char)ch : '_';
    }
    if (n == 0) {
        memcpy(out, "seed", 5);
        return;
    }
    out[n] = '\0';
}

static void history_clear(void)
{
    g_mgr.history_count = 0;
    g_mgr.history_next = 0;
}

static int history_add(int level_num, const char* seed, const char* path,
                       map_gen_job_status_t status)
{
    int idx = g_mgr.history_next;
    map_gen_job_record_t* rec = &g_mgr.history[idx];
    *rec = (map_gen_job_record_t){0};
    rec->level_num = level_num;
    memcpy(rec->seed, seed, sizeof(rec->seed));
    snprintf(rec->path, sizeof(rec->path), "%s", path ? path : "");
    rec->status = status;
    rec->queued_ms = now_ms();
    rec->run_id = g_mgr.run_id;

    g_mgr.history_next = (g_mgr.history_next + 1) % MAP_GEN_JOB_HISTORY_MAX;
    if (g_mgr.history_count < MAP_GEN_JOB_HISTORY_MAX) {
        g_mgr.history_count++;
    }
    return idx;
}

static map_gen_job_record_t* history_get_active(int idx, unsigned int run_id)
{
    if (idx < 0 || idx >= MAP_GEN_JOB_HISTORY_MAX) return NULL;
    map_gen_job_record_t* rec = &g_mgr.history[idx];
    if (rec->run_id != run_id) return NULL;
    return rec;
}

static void history_mark_started(int idx, unsigned int run_id)
{
    map_gen_job_record_t* rec = history_get_active(idx, run_id);
    if (!rec) return;
    rec->status = MAP_GEN_JOB_STATUS_GENERATING;
    rec->started_ms = now_ms();
}

static void history_mark_finished(int idx, unsigned int run_id,
                                  map_gen_job_status_t status)
{
    map_gen_job_record_t* rec = history_get_active(idx, run_id);
    if (!rec) return;
    rec->status = status;
    rec->finished_ms = now_ms();
    if (rec->started_ms > 0.0) {
        rec->duration_ms = rec->finished_ms - rec->started_ms;
    }
}

static void* worker_thread(void* arg)
{
    (void)arg;
    for (;;) {
        pthread_mutex_lock(&g_mgr.mutex);
        g_mgr.worker_busy = false;
        while (!g_mgr.has_pending_job && g_mgr.thread_running) {
            pthread_cond_wait(&g_mgr.work_cond, &g_mgr.mutex);
        }
        if (!g_mgr.thread_running) {
            pthread_mutex_unlock(&g_mgr.mutex);
            break;
        }
        g_mgr.worker_busy = true;
        map_gen_job_t job = g_mgr.pending_job;
        g_mgr.pending_job = (map_gen_job_t){0};
        g_mgr.has_pending_job = false;
        history_mark_started(job.history_idx, job.run_id);
        pthread_mutex_unlock(&g_mgr.mutex);

        char* data = map_gen_generate(&job.params);

        pthread_mutex_lock(&g_mgr.mutex);
        if (data) {
            history_mark_finished(job.history_idx, job.run_id, MAP_GEN_JOB_STATUS_GENERATED);
            // Discard any previous unwritten result (shouldn't happen with 1 worker, but be safe)
            if (g_mgr.has_result) {
                free(g_mgr.result.tmx_data);
            }
            g_mgr.result.level_num = job.params.level_num;
            memcpy(g_mgr.result.seed, job.params.seed, sizeof(g_mgr.result.seed));
            g_mgr.result.tmx_data  = data;
            g_mgr.result.history_idx = job.history_idx;
            g_mgr.result.run_id = job.run_id;
            g_mgr.has_result       = true;
        } else {
            history_mark_finished(job.history_idx, job.run_id, MAP_GEN_JOB_STATUS_FAILED);
            LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
                 "map_gen_manager: generation failed for level %d", job.params.level_num);
        }
        pthread_mutex_unlock(&g_mgr.mutex);
    }
    return NULL;
}

void map_gen_manager_init(void)
{
    g_mgr = (map_gen_manager_t){0};
    pthread_mutex_init(&g_mgr.mutex, NULL);
    pthread_cond_init(&g_mgr.work_cond, NULL);
    g_mgr.thread_running = true;
    pthread_create(&g_mgr.thread, NULL, worker_thread, NULL);
}

void map_gen_manager_shutdown(void)
{
    pthread_mutex_lock(&g_mgr.mutex);
    g_mgr.thread_running = false;
    g_mgr.pending_job = (map_gen_job_t){0};
    g_mgr.has_pending_job = false;
    pthread_cond_signal(&g_mgr.work_cond);
    pthread_mutex_unlock(&g_mgr.mutex);

    pthread_join(g_mgr.thread, NULL);

    if (g_mgr.has_result) {
        free(g_mgr.result.tmx_data);
        g_mgr.has_result = false;
    }

    pthread_mutex_destroy(&g_mgr.mutex);
    pthread_cond_destroy(&g_mgr.work_cond);
    g_mgr = (map_gen_manager_t){0};
}

static void enqueue_next_if_needed(void)
{
    // Called with mutex held or from main thread only — here we acquire the lock.
    // Advance next_to_queue past any levels already on disk.
    while (g_mgr.next_to_queue <= g_mgr.consumed_up_to + g_mgr.ahead_count) {
        char path[PATH_BUF_LEN];
        build_path(path, sizeof(path), g_mgr.seed, g_mgr.next_to_queue);
        if (file_exists(path)) {
            history_add(g_mgr.next_to_queue, g_mgr.seed, path, MAP_GEN_JOB_STATUS_FOUND_FILE);
            g_mgr.next_to_queue++;
            continue;
        }
        // Post job
        int history_idx = history_add(g_mgr.next_to_queue, g_mgr.seed, path,
                                      MAP_GEN_JOB_STATUS_PENDING);
        memcpy(g_mgr.pending_job.params.seed, g_mgr.seed,
               sizeof(g_mgr.pending_job.params.seed));
        g_mgr.pending_job.params.level_num = g_mgr.next_to_queue;
        g_mgr.pending_job.history_idx = history_idx;
        g_mgr.pending_job.run_id = g_mgr.run_id;
        g_mgr.has_pending_job = true;
        g_mgr.next_to_queue++;
        pthread_cond_signal(&g_mgr.work_cond);
        break;
    }
}

void map_gen_manager_update(void)
{
    if (!g_mgr.run_active) return;

    pthread_mutex_lock(&g_mgr.mutex);

    // Flush completed result to disk
    if (g_mgr.has_result) {
        if (!g_mgr.run_active || g_mgr.result.run_id != g_mgr.run_id ||
            strcmp(g_mgr.result.seed, g_mgr.seed) != 0) {
            history_mark_finished(g_mgr.result.history_idx, g_mgr.result.run_id,
                                  MAP_GEN_JOB_STATUS_DISCARDED_STALE);
            LOGC(LOGCAT_MAIN, LOG_LVL_INFO,
                 "map_gen_manager: discarded stale level %d for seed %s",
                 g_mgr.result.level_num, g_mgr.result.seed);
        } else {
            char path[PATH_BUF_LEN];
            build_path(path, sizeof(path), g_mgr.result.seed, g_mgr.result.level_num);

            FILE* f = fopen(path, "wb");
            if (f) {
                fwrite(g_mgr.result.tmx_data, 1, strlen(g_mgr.result.tmx_data), f);
                fclose(f);
                LOGC(LOGCAT_MAIN, LOG_LVL_INFO,
                     "map_gen_manager: wrote %s", path);
            } else {
                history_mark_finished(g_mgr.result.history_idx, g_mgr.result.run_id,
                                      MAP_GEN_JOB_STATUS_FAILED);
                LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
                     "map_gen_manager: failed to write %s", path);
            }
        }

        free(g_mgr.result.tmx_data);
        g_mgr.result.tmx_data = NULL;
        g_mgr.has_result = false;
    }

    // Queue next job if the worker is idle
    if (!g_mgr.has_pending_job) {
        enqueue_next_if_needed();
    }

    pthread_mutex_unlock(&g_mgr.mutex);
}

void map_gen_manager_start_run(const char* seed, int ahead_count)
{
    if (!seed || ahead_count < 1) return;

    pthread_mutex_lock(&g_mgr.mutex);

    sanitize_seed(g_mgr.seed, seed);
    g_mgr.run_id++;
    history_clear();
    g_mgr.ahead_count    = ahead_count;
    g_mgr.consumed_up_to = 0;
    g_mgr.next_to_queue  = 1;
    g_mgr.run_active     = true;

    // Drop any stale pending job from a previous run
    g_mgr.pending_job = (map_gen_job_t){0};
    g_mgr.has_pending_job = false;

    enqueue_next_if_needed();

    pthread_mutex_unlock(&g_mgr.mutex);
}

bool map_gen_manager_is_ready(int level_num)
{
    if (!g_mgr.run_active) return false;
    char path[PATH_BUF_LEN];
    build_path(path, sizeof(path), g_mgr.seed, level_num);
    return file_exists(path);
}

const char* map_gen_manager_level_path(int level_num)
{
    static char buf[PATH_BUF_LEN];
    build_path(buf, sizeof(buf), g_mgr.seed, level_num);
    return buf;
}

void map_gen_manager_consume(int level_num)
{
    pthread_mutex_lock(&g_mgr.mutex);
    if (level_num > g_mgr.consumed_up_to) {
        g_mgr.consumed_up_to = level_num;
    }
    if (!g_mgr.has_pending_job) {
        enqueue_next_if_needed();
    }
    pthread_mutex_unlock(&g_mgr.mutex);
}

void map_gen_manager_cancel_run(void)
{
    pthread_mutex_lock(&g_mgr.mutex);
    g_mgr.pending_job = (map_gen_job_t){0};
    g_mgr.has_pending_job = false;
    g_mgr.run_active      = false;
    if (g_mgr.has_result) {
        free(g_mgr.result.tmx_data);
        g_mgr.result.tmx_data = NULL;
        g_mgr.has_result = false;
    }
    pthread_mutex_unlock(&g_mgr.mutex);
}

bool map_gen_manager_is_idle(void)
{
    pthread_mutex_lock(&g_mgr.mutex);
    bool idle = !g_mgr.has_pending_job
             && !g_mgr.has_result
             && !g_mgr.worker_busy;
    pthread_mutex_unlock(&g_mgr.mutex);
    return idle;
}

int map_gen_manager_job_history(map_gen_job_snapshot_t* out, int max_count)
{
    if (!out || max_count <= 0) return 0;

    pthread_mutex_lock(&g_mgr.mutex);

    int count = g_mgr.history_count;
    if (count > max_count) count = max_count;
    int start = g_mgr.history_next - g_mgr.history_count;
    while (start < 0) start += MAP_GEN_JOB_HISTORY_MAX;

    for (int i = 0; i < count; ++i) {
        int idx = (start + i) % MAP_GEN_JOB_HISTORY_MAX;
        const map_gen_job_record_t* rec = &g_mgr.history[idx];
        out[i] = (map_gen_job_snapshot_t){
            .level_num = rec->level_num,
            .status = rec->status,
            .duration_ms = rec->duration_ms,
        };
        memcpy(out[i].seed, rec->seed, sizeof(out[i].seed));
        snprintf(out[i].path, sizeof(out[i].path), "%s", rec->path);
    }

    pthread_mutex_unlock(&g_mgr.mutex);
    return count;
}

const char* map_gen_manager_job_status_str(map_gen_job_status_t status)
{
    switch (status) {
        case MAP_GEN_JOB_STATUS_PENDING: return "PENDING";
        case MAP_GEN_JOB_STATUS_GENERATING: return "GENERATING";
        case MAP_GEN_JOB_STATUS_GENERATED: return "GENERATED";
        case MAP_GEN_JOB_STATUS_FOUND_FILE: return "FOUND_FILE";
        case MAP_GEN_JOB_STATUS_FAILED: return "FAILED";
        case MAP_GEN_JOB_STATUS_DISCARDED_STALE: return "DISCARDED_STALE";
        default: return "UNKNOWN";
    }
}

SYSTEMS_ADAPT_VOID(sys_map_gen_manager_update_adapt, map_gen_manager_update)

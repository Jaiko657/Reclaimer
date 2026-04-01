#include "game/services/level/map_gen_manager.h"
#include "game/services/level/map_gen.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/core/logger/logger.h"

#include <pthread.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define PATH_BUF_LEN 128

typedef struct {
    int              level_num;
    map_gen_params_t params;
} map_gen_job_t;

typedef struct {
    int   level_num;
    char  seed[17];
    char* tmx_data;
} map_gen_result_t;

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

    bool run_active;
    bool thread_running;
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

static void sanitize_seed(char out[17], const char* seed)
{
    int n = 0;
    for (const char* p = seed; p && *p && n < 16; ++p) {
        unsigned char ch = (unsigned char)*p;
        out[n++] = (isalnum(ch) || ch == '_' || ch == '-') ? (char)ch : '_';
    }
    if (n == 0) {
        memcpy(out, "seed", 5);
        return;
    }
    out[n] = '\0';
}

static void* worker_thread(void* arg)
{
    (void)arg;
    for (;;) {
        pthread_mutex_lock(&g_mgr.mutex);
        while (!g_mgr.has_pending_job && g_mgr.thread_running) {
            pthread_cond_wait(&g_mgr.work_cond, &g_mgr.mutex);
        }
        if (!g_mgr.thread_running) {
            pthread_mutex_unlock(&g_mgr.mutex);
            break;
        }
        map_gen_job_t job = g_mgr.pending_job;
        g_mgr.has_pending_job = false;
        pthread_mutex_unlock(&g_mgr.mutex);

        char* data = map_gen_generate(&job.params, job.level_num);

        pthread_mutex_lock(&g_mgr.mutex);
        if (data) {
            // Discard any previous unwritten result (shouldn't happen with 1 worker, but be safe)
            if (g_mgr.has_result) {
                free(g_mgr.result.tmx_data);
            }
            g_mgr.result.level_num = job.level_num;
            memcpy(g_mgr.result.seed, job.params.seed, sizeof(g_mgr.result.seed));
            g_mgr.result.tmx_data  = data;
            g_mgr.has_result       = true;
        } else {
            LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
                 "map_gen_manager: generation failed for level %d", job.level_num);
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
            g_mgr.next_to_queue++;
            continue;
        }
        // Post job
        g_mgr.pending_job.level_num = g_mgr.next_to_queue;
        memcpy(g_mgr.pending_job.params.seed, g_mgr.seed, sizeof(g_mgr.seed));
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
        if (!g_mgr.run_active || strcmp(g_mgr.result.seed, g_mgr.seed) != 0) {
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
    g_mgr.ahead_count    = ahead_count;
    g_mgr.consumed_up_to = 0;
    g_mgr.next_to_queue  = 1;
    g_mgr.run_active     = true;

    // Drop any stale pending job from a previous run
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
    g_mgr.has_pending_job = false;
    g_mgr.run_active      = false;
    if (g_mgr.has_result) {
        free(g_mgr.result.tmx_data);
        g_mgr.result.tmx_data = NULL;
        g_mgr.has_result = false;
    }
    pthread_mutex_unlock(&g_mgr.mutex);
}

SYSTEMS_ADAPT_VOID(sys_map_gen_manager_update_adapt, map_gen_manager_update)

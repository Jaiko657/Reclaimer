#pragma once

#include <stdbool.h>

#define MAP_GEN_JOB_HISTORY_MAX 64
#define MAP_GEN_JOB_PATH_MAX 128

typedef enum {
    MAP_GEN_JOB_STATUS_PENDING = 0,
    MAP_GEN_JOB_STATUS_GENERATING,
    MAP_GEN_JOB_STATUS_GENERATED,
    MAP_GEN_JOB_STATUS_FOUND_FILE,
    MAP_GEN_JOB_STATUS_FAILED,
    MAP_GEN_JOB_STATUS_DISCARDED_STALE,
} map_gen_job_status_t;

typedef struct {
    int level_num;
    char seed[17];
    char path[MAP_GEN_JOB_PATH_MAX];
    map_gen_job_status_t status;
    double duration_ms;
} map_gen_job_snapshot_t;

void map_gen_manager_init(void);
void map_gen_manager_shutdown(void);

// Called each frame on the main thread: flushes completed jobs to disk and queues next work.
void map_gen_manager_update(void);

// Begin a run. Queues generation for levels 1..ahead_count. Skips levels already on disk.
void map_gen_manager_start_run(const char* seed, int ahead_count);

// True if the TMX file for level_num already exists on disk.
bool map_gen_manager_is_ready(int level_num);

// Returns the expected path for level_num (static buffer — copy before calling again).
const char* map_gen_manager_level_path(int level_num);

// Mark level_num as consumed; triggers generation of the next not-yet-queued level.
void map_gen_manager_consume(int level_num);

// Cancel any in-progress or pending jobs and reset state. Does not delete files.
void map_gen_manager_cancel_run(void);

// True when the worker has nothing queued, nothing in flight, and no result
// waiting for the main thread to flush. Use after start_run / consume to know
// when all current generation work is fully complete.
bool map_gen_manager_is_idle(void);

int map_gen_manager_job_history(map_gen_job_snapshot_t* out, int max_count);
const char* map_gen_manager_job_status_str(map_gen_job_status_t status);

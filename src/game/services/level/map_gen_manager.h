#pragma once

#include <stdbool.h>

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

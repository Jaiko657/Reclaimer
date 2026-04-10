#if DEBUG_BUILD

#include "game/services/level/game_level_manager.h"
#include "game/services/level/map_gen_manager.h"
#include "engine/debug/debug_commands/debug_command_registry.h"

#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void handle_run_level_start_run(const char* args)
{
    if (!args || args[0] == '\0') {
        dbgcmd_replyf("usage: run level_start_run <seed> <ahead_count>\n");
        return;
    }

    char seed[256] = {0};
    int ahead = 0;
    if (sscanf(args, "%255s %d", seed, &ahead) != 2 || ahead < 1) {
        dbgcmd_replyf("level_start_run: bad args (need seed and ahead_count >= 1)\n");
        return;
    }

    game_level_manager_start_run(seed, ahead);
    dbgcmd_replyf("level_start_run: started run seed=%s ahead=%d\n", seed, ahead);
}

static void handle_run_level_go_next(const char* args)
{
    (void)args;
    if (!game_level_manager_is_run_active()) {
        dbgcmd_replyf("level_go_next: no active run\n");
        return;
    }
    if (!game_level_manager_is_next_level_ready()) {
        dbgcmd_replyf("level_go_next: next level not ready yet\n");
        return;
    }
    scene_load_err_t err = game_level_manager_go_to_next_level();
    dbgcmd_replyf("level_go_next: level=%d err=%s\n",
                  game_level_manager_current_level(),
                  engine_scenes_err_str(err));
}

static void handle_run_level_return_hub(const char* args)
{
    (void)args;
    scene_load_err_t err = game_level_manager_return_to_hub();
    dbgcmd_replyf("level_return_hub: err=%s\n", engine_scenes_err_str(err));
}

static void handle_run_level_reset(const char* args)
{
    (void)args;
    scene_load_err_t err = game_level_manager_reset_run();
    dbgcmd_replyf("level_reset: err=%s\n", engine_scenes_err_str(err));
}

static void handle_get_level_status(const char* args)
{
    (void)args;
    const char* scene_str = game_level_manager_current_scene() == LEVEL_SCENE_HUB ? "hub" : "map";
    int level    = game_level_manager_current_level();
    int next     = level + 1;
    int ahead    = next + 1;
    bool next_ready  = map_gen_manager_is_ready(next);
    bool ahead_ready = map_gen_manager_is_ready(ahead);

    dbgcmd_replyf("level_status: scene=%s level=%d next=%d ready=%s ahead=%d ready=%s\n",
                  scene_str, level,
                  next,  next_ready  ? "true" : "false",
                  ahead, ahead_ready ? "true" : "false");
}

static void handle_get_level_jobs(const char* args)
{
    (void)args;

    map_gen_job_snapshot_t jobs[MAP_GEN_JOB_HISTORY_MAX];
    int count = map_gen_manager_job_history(jobs, MAP_GEN_JOB_HISTORY_MAX);
    if (count <= 0) {
        dbgcmd_replyf("level_jobs: none\n");
        return;
    }

    dbgcmd_replyf("level_jobs: count=%d\n", count);
    for (int i = 0; i < count; ++i) {
        const map_gen_job_snapshot_t* job = &jobs[i];
        const char* status = map_gen_manager_job_status_str(job->status);
        if (job->status == MAP_GEN_JOB_STATUS_GENERATED ||
            job->status == MAP_GEN_JOB_STATUS_FAILED ||
            job->status == MAP_GEN_JOB_STATUS_DISCARDED_STALE) {
            dbgcmd_replyf("%d %s %.2fms %s\n",
                          job->level_num, status, job->duration_ms, job->path);
        } else {
            dbgcmd_replyf("%d %s %s\n", job->level_num, status, job->path);
        }
    }
}

/* Block until the map_gen worker has nothing pending, nothing in flight,
   and no unflushed result. Useful from integration tests so they don't have
   to guess a tick budget for asynchronous worker progress. */
static void handle_run_map_gen_wait_idle(const char* args)
{
    (void)args;
    /* Bound the wait — if the worker is somehow stuck, fail loudly instead
       of looping forever. ~10s of real time at 100µs/iter. */
    const int max_iterations = 100000;
    for (int i = 0; i < max_iterations; ++i) {
        if (map_gen_manager_is_idle()) {
            dbgcmd_replyf("map_gen_wait_idle: idle (after %d iterations)\n", i);
            return;
        }
        /* Drain any worker result so 'is_idle' can see clear state, and yield
           so the worker thread actually gets scheduling time. */
        map_gen_manager_update();
        sched_yield();
    }
    dbgcmd_replyf("map_gen_wait_idle: TIMED OUT — worker may be stuck\n");
}

void debug_command_register_level_manager(void)
{
    dbgcmd_register_run("level_start_run",   handle_run_level_start_run);
    dbgcmd_register_run("level_go_next",     handle_run_level_go_next);
    dbgcmd_register_run("level_return_hub",  handle_run_level_return_hub);
    dbgcmd_register_run("level_reset",       handle_run_level_reset);
    dbgcmd_register_run("map_gen_wait_idle", handle_run_map_gen_wait_idle);
    dbgcmd_register_get("level_status",      handle_get_level_status);
    dbgcmd_register_get("level_jobs",        handle_get_level_jobs);
}

#endif

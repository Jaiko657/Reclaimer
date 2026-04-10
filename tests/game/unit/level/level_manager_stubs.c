#include "level_manager_stubs.h"

#include "engine/app/engine_scenes/engine_scenes.h"
#include "engine/core/logger/logger.h"
#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/services/visibility/visibility.h"
#include "game/services/level/map_gen_manager.h"
#include "game/ecs/systems/ecs_gravity_gun.h"
#include "game/player_tools.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define LEVEL_STUB_MAX_LEVELS 32
#define LEVEL_STUB_PATH_BUF   128

typedef struct {
    /* map_gen_manager */
    bool    ready[LEVEL_STUB_MAX_LEVELS];
    int     start_run_calls;
    char    last_seed[32];
    int     last_ahead;
    int     cancel_calls;
    int     consume_calls;
    int     last_consumed_level;

    /* engine_scenes */
    scene_load_err_t transition_result;
    scene_load_err_t reload_fresh_result;
    int     transition_calls;
    char    last_transition_path[LEVEL_STUB_PATH_BUF];
    int     reload_fresh_calls;
    char    last_reload_path[LEVEL_STUB_PATH_BUF];

    /* visibility */
    int     fade_in_calls;
    int     fade_out_calls;

    /* preserve helpers */
    int     grav_force_equip_calls;
    int     noisemaker_gather_calls;
} level_stubs_t;

static level_stubs_t g;

void level_manager_stubs_reset(void)
{
    memset(&g, 0, sizeof(g));
    g.transition_result = SCENE_LOAD_ERR_NONE;
    g.reload_fresh_result = SCENE_LOAD_ERR_NONE;
}

/* ===== map_gen_manager ===== */

void map_gen_manager_init(void) { }
void map_gen_manager_shutdown(void) { }
void map_gen_manager_update(void) { }

void map_gen_manager_start_run(const char* seed, int ahead_count)
{
    g.start_run_calls++;
    snprintf(g.last_seed, sizeof(g.last_seed), "%s", seed ? seed : "");
    g.last_ahead = ahead_count;
}

bool map_gen_manager_is_ready(int level_num)
{
    if (level_num < 0 || level_num >= LEVEL_STUB_MAX_LEVELS) return false;
    return g.ready[level_num];
}

const char* map_gen_manager_level_path(int level_num)
{
    static char buf[LEVEL_STUB_PATH_BUF];
    snprintf(buf, sizeof(buf), "assets/maps/stub_level_%02d.tmx", level_num);
    return buf;
}

void map_gen_manager_consume(int level_num)
{
    g.consume_calls++;
    g.last_consumed_level = level_num;
}

void map_gen_manager_cancel_run(void) { g.cancel_calls++; }

bool map_gen_manager_is_idle(void) { return true; }

int map_gen_manager_job_history(map_gen_job_snapshot_t* out, int max_count)
{
    (void)out; (void)max_count;
    return 0;
}

const char* map_gen_manager_job_status_str(map_gen_job_status_t s)
{
    (void)s;
    return "stub";
}

/* ===== engine_scenes ===== */

void engine_scenes_transition_options_init(scene_transition_options_t* opts)
{
    if (!opts) return;
    opts->default_kind = SCENE_TRANSITION_REPLACE;
    opts->rule_count = 0;
}

bool engine_scenes_transition_options_add(scene_transition_options_t* opts,
                                          const char* entity_name,
                                          scene_transition_rule_kind_t kind)
{
    if (!opts || !entity_name) return false;
    if (opts->rule_count >= ENGINE_SCENES_MAX_RULES) return false;
    opts->rules[opts->rule_count].entity_name = entity_name;
    opts->rules[opts->rule_count].kind = kind;
    opts->rule_count++;
    return true;
}

scene_load_err_t engine_scenes_transition_to(const char* path,
                                             const scene_transition_options_t* opts)
{
    (void)opts;
    g.transition_calls++;
    snprintf(g.last_transition_path, sizeof(g.last_transition_path), "%s", path ? path : "");
    return g.transition_result;
}

scene_load_err_t engine_scenes_reload_fresh(const char* path)
{
    g.reload_fresh_calls++;
    snprintf(g.last_reload_path, sizeof(g.last_reload_path), "%s", path ? path : "");
    return g.reload_fresh_result;
}

const char* engine_scenes_err_str(scene_load_err_t err)
{
    (void)err;
    return "stub_err";
}

const char* engine_scenes_get_current_path(void) { return ""; }
void engine_scenes_set_current_path(const char* p) { (void)p; }

/* ===== visibility ===== */

void visibility_fade_in(float dur)  { (void)dur; g.fade_in_calls++; }
void visibility_fade_out(float dur) { (void)dur; g.fade_out_calls++; }

/* debug_command + dbgcmd_* are provided as inline no-ops by the registry
   header when DEBUG_BUILD=0, which is what we compile with for unit tests.
   No stub bodies needed here. */

/* ===== preserve helpers ===== */

void grav_gun_force_equip_unheld_to_player(void) { g.grav_force_equip_calls++; }
void player_tools_noisemaker_gather_world(void)  { g.noisemaker_gather_calls++; }

/* ===== getters used by tests ===== */

void level_stub_map_gen_set_ready(int level_num, bool r)
{
    if (level_num < 0 || level_num >= LEVEL_STUB_MAX_LEVELS) return;
    g.ready[level_num] = r;
}

int   level_stub_map_gen_start_run_calls(void)  { return g.start_run_calls; }
const char* level_stub_map_gen_last_seed(void)  { return g.last_seed; }
int   level_stub_map_gen_last_ahead(void)       { return g.last_ahead; }
int   level_stub_map_gen_cancel_calls(void)     { return g.cancel_calls; }
int   level_stub_map_gen_consume_calls(void)    { return g.consume_calls; }
int   level_stub_map_gen_last_consumed_level(void) { return g.last_consumed_level; }

void level_stub_scenes_set_transition_result(scene_load_err_t e) { g.transition_result = e; }
void level_stub_scenes_set_reload_fresh_result(scene_load_err_t e){ g.reload_fresh_result = e; }
int  level_stub_scenes_transition_calls(void)        { return g.transition_calls; }
const char* level_stub_scenes_last_transition_path(void){ return g.last_transition_path; }
int  level_stub_scenes_reload_fresh_calls(void)      { return g.reload_fresh_calls; }
const char* level_stub_scenes_last_reload_path(void) { return g.last_reload_path; }

int level_stub_visibility_fade_in_calls(void)  { return g.fade_in_calls; }
int level_stub_visibility_fade_out_calls(void) { return g.fade_out_calls; }

int level_stub_grav_gun_force_equip_calls(void) { return g.grav_force_equip_calls; }
int level_stub_noisemaker_gather_calls(void)    { return g.noisemaker_gather_calls; }

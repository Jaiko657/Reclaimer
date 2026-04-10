#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "engine/app/engine_scenes/engine_scenes.h"

// Reset all stub-recorded state between tests.
void level_manager_stubs_reset(void);

// ---- map_gen_manager stubs ----
void  level_stub_map_gen_set_ready(int level_num, bool ready);
int   level_stub_map_gen_start_run_calls(void);
const char* level_stub_map_gen_last_seed(void);
int   level_stub_map_gen_last_ahead(void);
int   level_stub_map_gen_cancel_calls(void);
int   level_stub_map_gen_consume_calls(void);
int   level_stub_map_gen_last_consumed_level(void);

// ---- engine_scenes stubs ----
void              level_stub_scenes_set_transition_result(scene_load_err_t err);
void              level_stub_scenes_set_reload_fresh_result(scene_load_err_t err);
int               level_stub_scenes_transition_calls(void);
const char*       level_stub_scenes_last_transition_path(void);
int               level_stub_scenes_reload_fresh_calls(void);
const char*       level_stub_scenes_last_reload_path(void);

// ---- visibility stubs ----
int level_stub_visibility_fade_in_calls(void);
int level_stub_visibility_fade_out_calls(void);

// ---- preserve helpers ----
int level_stub_grav_gun_force_equip_calls(void);
int level_stub_noisemaker_gather_calls(void);

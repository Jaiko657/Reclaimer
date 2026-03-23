#include "engine_stubs.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "engine/core/asset/asset.h"
#include "engine/ecs/ecs.h"
#include "game/ecs/ecs_game.h"
#include "engine/ecs/ecs_physics.h"
#include "engine/core/input/input.h"
#include "engine/core/logger/logger.h"
#include "engine/core/platform/platform.h"
#include "engine/renderer/renderer.h"
#include "engine/services/toast/toast.h"
#include "engine/prefab/loading/pf_loading.h"
#include "engine/prefab/loading/pf_post_spawn_jobs.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/core/ecs_engine_components.h"
#include "engine/app/engine_phases/engine_phase.h"
#include "engine/services/name_entity_map/name_entity_map.h"
#include "engine/world/world_query.h"
#include "engine/world/world_map.h"
#include <stddef.h>

int g_platform_init_calls = 0;
int g_log_set_min_level_calls = 0;
int g_ui_toast_init_calls = 0;
int g_ui_toast_update_calls = 0;
int g_input_init_calls = 0;
int g_asset_init_calls = 0;
int g_asset_shutdown_calls = 0;
int g_ecs_init_calls = 0;
int g_ecs_shutdown_calls = 0;
int g_ecs_engine_init_calls = 0;
int g_ecs_game_init_calls = 0;
int g_ecs_engine_shutdown_calls = 0;
int g_ecs_game_shutdown_calls = 0;
int g_ecs_register_game_systems_calls = 0;
int g_ecs_phys_destroy_all_calls = 0;
int g_renderer_init_calls = 0;
int g_renderer_shutdown_calls = 0;
int g_renderer_bind_calls = 0;
int g_camera_init_calls = 0;
int g_camera_shutdown_calls = 0;
int g_camera_set_config_calls = 0;
int g_world_shutdown_calls = 0;
int g_init_entities_calls = 0;
int g_world_load_calls = 0;
int g_world_load_from_tmx_calls = 0;
int g_input_begin_frame_calls = 0;
int g_input_for_tick_calls = 0;
int g_platform_should_close_calls = 0;
int g_systems_tick_calls = 0;
int g_systems_present_calls = 0;
int g_systems_registration_init_calls = 0;

int g_renderer_init_width = 0;
int g_renderer_init_height = 0;
int g_renderer_init_fps = 0;
char g_renderer_init_title[64] = {0};
bool g_pf_spawn_from_map_ok = true;
int g_pf_spawn_emit_count = 0;
ecs_entity_t g_pf_spawn_emit_entities[8] = {0};
char g_pf_spawn_emit_names[8][64] = {{0}};
pf_post_spawn_jobs_report_t g_pf_post_spawn_jobs_report = {0};

char g_world_load_last_path[256] = {0};
bool g_world_load_results[8] = {0};
int g_world_load_result_count = 0;
int g_world_load_result_index = 0;

bool g_renderer_init_result = true;
bool g_renderer_bind_result = true;
bool g_init_entities_result = true;
int g_platform_should_close_after = 0;
float g_time_frame_dt = 0.0f;

int g_world_px_w = 0;
int g_world_px_h = 0;
camera_config_t g_camera_cfg = {0};
camera_view_t g_camera_view = {0};
static world_map_t g_default_world_map = {0};
const world_map_t* g_world_get_map_ptr = &g_default_world_map;
bool g_world_areas_load_result = true;
bool g_room_graph_rebuild_result = true;
int g_world_areas_load_calls = 0;
int g_room_graph_rebuild_calls = 0;
int g_name_entity_map_get_calls = 0;
int g_name_entity_map_unbind_calls = 0;
int g_name_entity_map_bind_calls = 0;
bool g_name_entity_map_bind_result = true;

typedef struct {
    char name[64];
    ecs_entity_t entity;
    bool used;
} stub_name_map_entry_t;

static stub_name_map_entry_t g_name_map_entries[32] = {0};

ComponentMask ecs_mask[ECS_MAX_ENTITIES] = {0};
uint32_t ecs_gen[ECS_MAX_ENTITIES] = {0};
uint32_t ecs_next_gen[ECS_MAX_ENTITIES] = {0};
cmp_position_t cmp_pos[ECS_MAX_ENTITIES] = {0};
cmp_velocity_t cmp_vel[ECS_MAX_ENTITIES] = {0};
cmp_name_t cmp_name[ECS_MAX_ENTITIES] = {0};
ecs_component_t CMP_POS = 0;
ecs_component_t CMP_VEL = 1;
ecs_component_t CMP_SPR = 2;
ecs_component_t CMP_ANIM = 3;
ecs_component_t CMP_COL = 4;
ecs_component_t CMP_TRIGGER = 5;
ecs_component_t CMP_BILLBOARD = 6;
ecs_component_t CMP_NAME = 7;
ecs_component_t CMP_PHYS_BODY = 8;

void engine_stub_name_map_clear(void)
{
    memset(g_name_map_entries, 0, sizeof(g_name_map_entries));
}

bool engine_stub_name_map_set(const char* name, ecs_entity_t entity)
{
    if (!name || name[0] == '\0') return false;
    for (size_t i = 0; i < sizeof(g_name_map_entries) / sizeof(g_name_map_entries[0]); ++i) {
        if (g_name_map_entries[i].used && strcmp(g_name_map_entries[i].name, name) == 0) {
            g_name_map_entries[i].entity = entity;
            return true;
        }
    }
    for (size_t i = 0; i < sizeof(g_name_map_entries) / sizeof(g_name_map_entries[0]); ++i) {
        if (g_name_map_entries[i].used) continue;
        g_name_map_entries[i].used = true;
        snprintf(g_name_map_entries[i].name, sizeof(g_name_map_entries[i].name), "%s", name);
        g_name_map_entries[i].entity = entity;
        return true;
    }
    return false;
}

void engine_stub_reset(void)
{
    g_platform_init_calls = 0;
    g_log_set_min_level_calls = 0;
    g_ui_toast_init_calls = 0;
    g_ui_toast_update_calls = 0;
    g_input_init_calls = 0;
    g_asset_init_calls = 0;
    g_asset_shutdown_calls = 0;
    g_ecs_init_calls = 0;
    g_ecs_shutdown_calls = 0;
    g_ecs_engine_init_calls = 0;
    g_ecs_game_init_calls = 0;
    g_ecs_engine_shutdown_calls = 0;
    g_ecs_game_shutdown_calls = 0;
    g_ecs_register_game_systems_calls = 0;
    g_ecs_phys_destroy_all_calls = 0;
    g_renderer_init_calls = 0;
    g_renderer_shutdown_calls = 0;
    g_renderer_bind_calls = 0;
    g_camera_init_calls = 0;
    g_camera_shutdown_calls = 0;
    g_camera_set_config_calls = 0;
    g_world_shutdown_calls = 0;
    g_init_entities_calls = 0;
    g_world_load_calls = 0;
    g_world_load_from_tmx_calls = 0;
    g_input_begin_frame_calls = 0;
    g_input_for_tick_calls = 0;
    g_systems_tick_calls = 0;
    g_systems_present_calls = 0;
    g_systems_registration_init_calls = 0;
    g_platform_should_close_calls = 0;

    g_renderer_init_width = 0;
    g_renderer_init_height = 0;
    g_renderer_init_fps = 0;
    g_renderer_init_title[0] = '\0';
    g_pf_spawn_from_map_ok = true;
    g_pf_spawn_emit_count = 0;
    memset(g_pf_spawn_emit_entities, 0, sizeof(g_pf_spawn_emit_entities));
    memset(g_pf_spawn_emit_names, 0, sizeof(g_pf_spawn_emit_names));
    g_pf_post_spawn_jobs_report = (pf_post_spawn_jobs_report_t){0};

    g_world_load_last_path[0] = '\0';
    memset(g_world_load_results, 0, sizeof(g_world_load_results));
    g_world_load_result_count = 0;
    g_world_load_result_index = 0;

    g_renderer_init_result = true;
    g_renderer_bind_result = true;
    g_init_entities_result = true;
    g_platform_should_close_after = 0;
    g_time_frame_dt = 0.0f;

    g_world_px_w = 0;
    g_world_px_h = 0;
    g_camera_cfg = (camera_config_t){0};
    g_camera_view = (camera_view_t){0};
    g_world_get_map_ptr = &g_default_world_map;
    g_world_areas_load_result = true;
    g_room_graph_rebuild_result = true;
    g_world_areas_load_calls = 0;
    g_room_graph_rebuild_calls = 0;
    g_name_entity_map_get_calls = 0;
    g_name_entity_map_unbind_calls = 0;
    g_name_entity_map_bind_calls = 0;
    g_name_entity_map_bind_result = true;
    engine_stub_name_map_clear();
    memset(ecs_mask, 0, sizeof(ecs_mask));
    memset(ecs_gen, 0, sizeof(ecs_gen));
    memset(ecs_next_gen, 0, sizeof(ecs_next_gen));
    memset(cmp_pos, 0, sizeof(cmp_pos));
    memset(cmp_vel, 0, sizeof(cmp_vel));
    memset(cmp_name, 0, sizeof(cmp_name));
}

void platform_init(const platform_init_opts_t* opts)
{
    (void)opts;
    g_platform_init_calls++;
}

bool platform_should_close(void)
{
    g_platform_should_close_calls++;
    return g_platform_should_close_calls > g_platform_should_close_after;
}

void platform_poll_events(void)
{
}

void platform_on_game_tick(void)
{
}

const char* engine_debug_args_find_work_dir_override(int argc, char** argv,
                                                     char* out_buf, size_t out_buf_size)
{
    (void)argc;
    (void)argv;
    (void)out_buf;
    (void)out_buf_size;
    return NULL;
}

void log_set_min_level(log_level_t lvl)
{
    (void)lvl;
    g_log_set_min_level_calls++;
}

void ui_toast_init(void)
{
    g_ui_toast_init_calls++;
}

void ui_toast_update(float dt)
{
    (void)dt;
    g_ui_toast_update_calls++;
}

void input_init(void)
{
    g_input_init_calls++;
}


void asset_init(void)
{
    g_asset_init_calls++;
}

void asset_shutdown(void)
{
    g_asset_shutdown_calls++;
}

void ecs_init(void)
{
    g_ecs_init_calls++;
}

void ecs_shutdown(void)
{
    g_ecs_shutdown_calls++;
}

int ent_index_checked(ecs_entity_t e)
{
    if (e.idx >= ECS_MAX_ENTITIES) return -1;
    if (e.gen == 0u) return -1;
    if (ecs_gen[e.idx] != e.gen) return -1;
    return (int)e.idx;
}

int ent_index_unchecked(ecs_entity_t e)
{
    if (e.idx >= ECS_MAX_ENTITIES) return -1;
    return (int)e.idx;
}

bool ecs_alive_idx(int i)
{
    return i >= 0 && i < ECS_MAX_ENTITIES && ecs_gen[i] != 0u;
}

bool ecs_alive_handle(ecs_entity_t e)
{
    return ent_index_checked(e) >= 0;
}

ecs_entity_t handle_from_index(int i)
{
    if (i < 0 || i >= ECS_MAX_ENTITIES || ecs_gen[i] == 0u) return ecs_null();
    return (ecs_entity_t){ .idx = (uint32_t)i, .gen = ecs_gen[i] };
}

void ecs_destroy(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    ecs_gen[idx] = 0u;
    ecs_mask[idx] = 0;
    memset(&cmp_pos[idx], 0, sizeof(cmp_pos[idx]));
    memset(&cmp_vel[idx], 0, sizeof(cmp_vel[idx]));
    memset(&cmp_name[idx], 0, sizeof(cmp_name[idx]));
}

void ecs_engine_init(void)
{
    g_ecs_engine_init_calls++;
}

void ecs_game_init(void)
{
    g_ecs_game_init_calls++;
}

void ecs_engine_shutdown(void)
{
    g_ecs_engine_shutdown_calls++;
}

void ecs_game_shutdown(void)
{
    g_ecs_game_shutdown_calls++;
}

void ecs_register_game_systems(void)
{
    g_ecs_register_game_systems_calls++;
}

void ecs_phys_destroy_all(void)
{
    g_ecs_phys_destroy_all_calls++;
}

bool world_load_from_tmx(const char* tmx_path, const char* collision_layer_name)
{
    (void)collision_layer_name;
    g_world_load_calls++;
    g_world_load_from_tmx_calls++;
    if (tmx_path) {
        snprintf(g_world_load_last_path, sizeof(g_world_load_last_path), "%s", tmx_path);
    } else {
        g_world_load_last_path[0] = '\0';
    }
    if (g_world_load_result_index < g_world_load_result_count) {
        return g_world_load_results[g_world_load_result_index++];
    }
    return true;
}

void world_shutdown(void)
{
    g_world_shutdown_calls++;
}

bool world_size_px(int* out_w, int* out_h)
{
    if (out_w) *out_w = g_world_px_w;
    if (out_h) *out_h = g_world_px_h;
    return true;
}

bool renderer_init(int width, int height, const char* title, int target_fps)
{
    g_renderer_init_calls++;
    g_renderer_init_width = width;
    g_renderer_init_height = height;
    g_renderer_init_fps = target_fps;
    snprintf(g_renderer_init_title, sizeof(g_renderer_init_title), "%s", title ? title : "");
    return g_renderer_init_result;
}

bool renderer_bind_world_map(void)
{
    g_renderer_bind_calls++;
    return g_renderer_bind_result;
}

void renderer_shutdown(void)
{
    g_renderer_shutdown_calls++;
}

void renderer_ui_registry_init(void)
{
}

void renderer_ui_register_layer(renderer_ui_layer_fn fn, void* data, int order)
{
    (void)fn;
    (void)data;
    (void)order;
}

void renderer_overlay_registry_init(void)
{
}

void renderer_overlay_register_layer(renderer_overlay_layer_fn fn, void* data, int order)
{
    (void)fn;
    (void)data;
    (void)order;
}

void camera_init(void)
{
    g_camera_init_calls++;
}

void camera_shutdown(void)
{
    g_camera_shutdown_calls++;
}

camera_config_t camera_get_config(void)
{
    return g_camera_cfg;
}

void camera_set_config(const camera_config_t* cfg)
{
    g_camera_set_config_calls++;
    if (cfg) g_camera_cfg = *cfg;
}

camera_view_t camera_get_view(void)
{
    return g_camera_view;
}

bool init_entities(const char* tmx_path)
{
    (void)tmx_path;
    g_init_entities_calls++;
    return g_init_entities_result;
}

ecs_entity_t ecs_find_player(void)
{
    return (ecs_entity_t){1u, 1u};
}

bool log_would_log(log_level_t lvl)
{
    (void)lvl;
    return true;
}

void log_msg(log_level_t lvl, const log_cat_t* cat, const char* fmt, ...)
{
    (void)lvl;
    (void)cat;
    (void)fmt;
}

void input_begin_frame(void)
{
    g_input_begin_frame_calls++;
}

input_t input_for_tick(void)
{
    g_input_for_tick_calls++;
    return (input_t){0};
}

#if !defined(ENGINE_APP_TESTS_USE_REAL_SCHEDULER)
void engine_scheduler_tick(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
    g_systems_tick_calls++;
}

void engine_scheduler_present(float dt)
{
    (void)dt;
    g_systems_present_calls++;
}

void engine_scheduler_init(void) {}
#endif

void engine_register_systems(void)
{
    g_systems_registration_init_calls++;
}

void schedule_systems_game_register_all(void)
{
    ecs_register_game_systems();
}

void camera_tick(float dt)
{
    (void)dt;
}

float time_frame_dt(void)
{
    return g_time_frame_dt;
}

void input_engine_register_actions(void) {}
void input_engine_bind_defaults(void) {}
void fx_anim_library_init(void) {}
bool fx_anim_library_load_presets_dir(const char* dir) { (void)dir; return true; }
void fx_anim_library_shutdown(void) {}
void visibility_init(void) {}
void visibility_shutdown(void) {}
void name_entity_map_init(void) {}
void name_entity_map_shutdown(void) {}
void room_entity_map_init(void) {}
void room_entity_map_shutdown(void) {}
void room_graph_shutdown(void) {}
void nav_cost_grid_shutdown(void) {}
void world_areas_shutdown(void) {}

void pf_register_engine_components(void) {}
void pf_post_spawn_jobs_init(void) {}
void pf_post_spawn_jobs_shutdown(void) {}
void pf_post_spawn_jobs_reset(void) {}
void pf_post_spawn_jobs_run(int max_passes, pf_post_spawn_jobs_report_t* out_report)
{
    (void)max_passes;
    if (out_report) *out_report = g_pf_post_spawn_jobs_report;
}

bool name_entity_map_get(const char* name, ecs_entity_t* out_entity)
{
    g_name_entity_map_get_calls++;
    if (!name || name[0] == '\0') {
        if (out_entity) *out_entity = ecs_null();
        return false;
    }
    for (size_t i = 0; i < sizeof(g_name_map_entries) / sizeof(g_name_map_entries[0]); ++i) {
        if (!g_name_map_entries[i].used) continue;
        if (strcmp(g_name_map_entries[i].name, name) != 0) continue;
        if (out_entity) *out_entity = g_name_map_entries[i].entity;
        return true;
    }
    if (out_entity) *out_entity = ecs_null();
    return false;
}

bool name_entity_map_unbind(const char* name, ecs_entity_t entity)
{
    g_name_entity_map_unbind_calls++;
    if (!name || name[0] == '\0') return false;
    for (size_t i = 0; i < sizeof(g_name_map_entries) / sizeof(g_name_map_entries[0]); ++i) {
        if (!g_name_map_entries[i].used) continue;
        if (strcmp(g_name_map_entries[i].name, name) != 0) continue;
        if (g_name_map_entries[i].entity.idx != entity.idx ||
            g_name_map_entries[i].entity.gen != entity.gen) {
            return false;
        }
        g_name_map_entries[i].used = false;
        memset(g_name_map_entries[i].name, 0, sizeof(g_name_map_entries[i].name));
        g_name_map_entries[i].entity = ecs_null();
        return true;
    }
    return false;
}

bool name_entity_map_bind(const char* name, ecs_entity_t entity)
{
    g_name_entity_map_bind_calls++;
    if (!g_name_entity_map_bind_result) return false;
    return engine_stub_name_map_set(name, entity);
}

const world_map_t* world_get_map(void)
{
    return g_world_get_map_ptr;
}

bool world_areas_load(const world_map_t* map)
{
    (void)map;
    g_world_areas_load_calls++;
    return g_world_areas_load_result;
}

bool room_graph_rebuild_from_world_areas(void)
{
    g_room_graph_rebuild_calls++;
    return g_room_graph_rebuild_result;
}

bool pf_spawn_from_map_tracked(const world_map_t* map,
                               const char* tmx_path,
                               pf_spawned_entity_fn on_spawned,
                               void* user,
                               pf_spawn_from_map_result_t* out_result)
{
    (void)map;
    (void)tmx_path;
    if (g_pf_spawn_from_map_ok && on_spawned) {
        for (int i = 0; i < g_pf_spawn_emit_count; ++i) {
            if (g_pf_spawn_emit_names[i][0] != '\0') {
                (void)engine_stub_name_map_set(g_pf_spawn_emit_names[i], g_pf_spawn_emit_entities[i]);
            }
            on_spawned(g_pf_spawn_emit_entities[i], user);
        }
    }
    if (out_result) {
        out_result->spawned_count = g_pf_spawn_from_map_ok ? (size_t)g_pf_spawn_emit_count : 0u;
        out_result->failed_count = g_pf_spawn_from_map_ok ? 0u : 1u;
    }
    return g_pf_spawn_from_map_ok;
}

#if !defined(ENGINE_APP_TESTS_USE_REAL_PHASE)
void engine_phase_register_engine_hooks(void) {}
void engine_phase_run(engine_phase_t phase) { (void)phase; }
void engine_phase_shutdown(void) {}
#endif

#if !defined(ENGINE_APP_TESTS_USE_REAL_SCENES)
static char g_current_scene_tmx[256] = {0};

const char* engine_scenes_get_current_path(void)
{
    return g_current_scene_tmx;
}

void engine_scenes_set_current_path(const char* tmx_path)
{
    snprintf(g_current_scene_tmx, sizeof(g_current_scene_tmx), "%s", tmx_path ? tmx_path : "");
}
#endif

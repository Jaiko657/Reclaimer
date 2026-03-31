#include "ecs_core_stubs.h"

#include <string.h>

#include "engine/ecs/core/ecs_core.h"
#include "engine/core/asset/asset.h"
#include "engine/services/camera/camera.h"
#include "engine/services/toast/toast.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "game/ecs/schedule_systems_game_register_all.h"
#include "engine/core/logger/logger.h"
#include "engine/world/world_map.h"
#include "engine/world/world_query.h"
#include "engine/world/world_areas.h"
#include "engine/core/gfx/gfx.h"
#include "engine/services/effects/effects.h"
#include "engine/services/effects/fx_anim_library.h"
#include "engine/renderer/renderer.h"
#include "engine/prefab/loading/pf_loading.h"
#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_player_helpers.h"
#include "game/player_tools.h"
#include "game/services/doors/door_registry.h"

/* Lightweight AI_TASK for ecs_anim_controller (full component file not linked here). */
ecs_component_t CMP_AI_TASK;
cmp_ai_task_t cmp_ai_task[ECS_MAX_ENTITIES];
ecs_component_t CMP_MECH_ACTION = 20;
cmp_mech_action_t cmp_mech_action[ECS_MAX_ENTITIES];
cmp_movement_alarm_t cmp_movement_alarm[ECS_MAX_ENTITIES];
ecs_component_t CMP_MOVEMENT_ALARM = 63;
ecs_component_t CMP_OPENS_DOOR = 35;

static void ecs_ai_task_test_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_ai_task[idx] = (cmp_ai_task_t){0};
}

void ecs_component_ai_task_register(void)
{
    CMP_AI_TASK = ecs_component_register("AI_TASK");
    ecs_register_component_destroy_hook(CMP_AI_TASK, ecs_ai_task_test_on_destroy);
}

ecs_entity_t ecs_find_player(void)
{
    return ecs_null();
}

int g_asset_acquire_calls = 0;
int g_asset_release_calls = 0;
int g_asset_addref_calls = 0;
int g_asset_collect_calls = 0;
bool g_asset_valid_result = true;

int g_phys_create_calls = 0;
int g_phys_destroy_calls = 0;

int g_world_door_register_calls = 0;
int g_world_door_unregister_calls = 0;
int g_world_door_last_count = 0;
door_tile_xy_t g_world_door_last_tiles[4];

int g_door_registry_add_calls = 0;
int g_door_registry_remove_calls = 0;

int g_world_resolve_mtv_calls = 0;
int g_world_apply_edits_calls = 0;

int g_ecs_register_system_calls = 0;
int g_ecs_phase_calls[PHASE_COUNT] = {0};
int g_ecs_phase_order[16] = {0};
int g_ecs_phase_order_count = 0;

int g_log_warn_calls = 0;
int g_log_error_calls = 0;

int g_fx_lines_clear_calls = 0;
int g_name_map_add_calls = 0;
int g_name_map_destroy_calls = 0;
const world_map_t* g_world_get_map_ptr = NULL;
int g_world_tile_anim_disable_calls = 0;
int g_world_set_tile_gid_calls = 0;
int g_world_tile_anim_disable_last_layer = -1;
int g_world_tile_anim_disable_last_tx = -1;
int g_world_tile_anim_disable_last_ty = -1;
bool g_world_tile_anim_disable_last_disable = false;
int g_world_set_tile_gid_last_layer = -1;
int g_world_set_tile_gid_last_tx = -1;
int g_world_set_tile_gid_last_ty = -1;
uint32_t g_world_set_tile_gid_last_gid = 0u;
int g_world_subtile_size_value = 16;

#define ECS_STUB_SCHED_MAX 256
typedef struct {
    systems_phase_t phase;
    int order;
    systems_fn fn;
    const char* name;
} ecs_stub_sched_entry_t;
static ecs_stub_sched_entry_t g_sched[ECS_STUB_SCHED_MAX];
static size_t g_sched_n;

extern void sys_effects_tick_begin_adapt(float dt, const input_t* in);
extern void sys_physics_adapt(float dt, const input_t* in);
extern void sys_prox_build_adapt(float dt, const input_t* in);
extern void sys_billboards_adapt(float dt, const input_t* in);

void ecs_core_stub_reset(void)
{
    g_asset_acquire_calls = 0;
    g_asset_release_calls = 0;
    g_asset_addref_calls = 0;
    g_asset_collect_calls = 0;
    g_asset_valid_result = true;

    g_phys_create_calls = 0;
    g_phys_destroy_calls = 0;

    g_world_door_register_calls = 0;
    g_world_door_unregister_calls = 0;
    g_world_door_last_count = 0;
    memset(g_world_door_last_tiles, 0, sizeof(g_world_door_last_tiles));

    g_world_resolve_mtv_calls = 0;
    g_world_apply_edits_calls = 0;

    g_ecs_register_system_calls = 0;
    memset(g_ecs_phase_calls, 0, sizeof(g_ecs_phase_calls));
    memset(g_ecs_phase_order, 0, sizeof(g_ecs_phase_order));
    g_ecs_phase_order_count = 0;
    g_log_warn_calls = 0;
    g_log_error_calls = 0;

    g_fx_lines_clear_calls = 0;
    g_name_map_add_calls = 0;
    g_name_map_destroy_calls = 0;
    g_world_get_map_ptr = NULL;
    g_world_tile_anim_disable_calls = 0;
    g_world_set_tile_gid_calls = 0;
    g_world_tile_anim_disable_last_layer = -1;
    g_world_tile_anim_disable_last_tx = -1;
    g_world_tile_anim_disable_last_ty = -1;
    g_world_tile_anim_disable_last_disable = false;
    g_world_set_tile_gid_last_layer = -1;
    g_world_set_tile_gid_last_tx = -1;
    g_world_set_tile_gid_last_ty = -1;
    g_world_set_tile_gid_last_gid = 0u;
    g_world_subtile_size_value = 16;
    g_sched_n = 0;
}

tex_handle_t asset_acquire_texture(const char* path)
{
    (void)path;
    g_asset_acquire_calls++;
    return (tex_handle_t){1, 1};
}

void asset_release_texture(tex_handle_t h)
{
    (void)h;
    g_asset_release_calls++;
}

void asset_addref_texture(tex_handle_t h)
{
    (void)h;
    g_asset_addref_calls++;
}

void asset_collect(void)
{
    g_asset_collect_calls++;
}

bool asset_texture_valid(tex_handle_t h)
{
    (void)h;
    return g_asset_valid_result;
}

void ecs_phys_body_create_for_entity(int idx)
{
    g_phys_create_calls++;
    cmp_phys_body[idx].created = true;
}

void ecs_phys_body_destroy_for_entity(int idx)
{
    g_phys_destroy_calls++;
    cmp_phys_body[idx].created = false;
}

void engine_scheduler_init(void)
{
}

void engine_scheduler_register(systems_phase_t phase, int order, systems_fn fn, const char* name)
{
    if (g_sched_n >= ECS_STUB_SCHED_MAX) return;
    g_sched[g_sched_n++] = (ecs_stub_sched_entry_t){ .phase = phase, .order = order, .fn = fn, .name = name };
    g_ecs_register_system_calls++;
}

void engine_scheduler_run_phase(systems_phase_t phase, float dt, const input_t* in)
{
    if ((int)phase >= 0 && phase < PHASE_COUNT) {
        g_ecs_phase_calls[phase]++;
        if (g_ecs_phase_order_count < (int)(sizeof(g_ecs_phase_order) / sizeof(g_ecs_phase_order[0]))) {
            g_ecs_phase_order[g_ecs_phase_order_count++] = phase;
        }
    }

    int idxs[ECS_STUB_SCHED_MAX];
    size_t n = 0;
    for (size_t i = 0; i < g_sched_n; ++i) {
        if (g_sched[i].phase != phase || !g_sched[i].fn) continue;
        if (n < ECS_STUB_SCHED_MAX) idxs[n++] = (int)i;
    }
    for (size_t a = 0; a < n; ++a) {
        for (size_t b = a + 1; b < n; ++b) {
            if (g_sched[idxs[a]].order > g_sched[idxs[b]].order) {
                int tmp = idxs[a];
                idxs[a] = idxs[b];
                idxs[b] = tmp;
            }
        }
    }
    for (size_t i = 0; i < n; ++i) {
        g_sched[idxs[i]].fn(dt, in);
    }
}

void engine_scheduler_tick(float dt, const input_t* in)
{
    engine_scheduler_run_phase(PHASE_INPUT, dt, in);
    engine_scheduler_run_phase(PHASE_SIM_PRE, dt, in);
    engine_scheduler_run_phase(PHASE_PHYSICS, dt, in);
    engine_scheduler_run_phase(PHASE_SIM_POST, dt, in);
    engine_scheduler_run_phase(PHASE_DEBUG, dt, in);
}

void engine_scheduler_present(float frame_dt)
{
    engine_scheduler_run_phase(PHASE_PRE_RENDER, frame_dt, NULL);
    engine_scheduler_run_phase(PHASE_RENDER, frame_dt, NULL);
}

void engine_register_systems(void)
{
    engine_scheduler_register(PHASE_INPUT, -100, sys_effects_tick_begin_adapt, "effects_tick_begin");
    engine_scheduler_register(PHASE_PHYSICS, 100, sys_physics_adapt, "physics");
    engine_scheduler_register(PHASE_SIM_POST, 100, sys_prox_build_adapt, "proximity_view");
    engine_scheduler_register(PHASE_SIM_POST, 200, sys_billboards_adapt, "billboards");
    engine_scheduler_register(PHASE_SIM_POST, 300, NULL, "world_apply_edits");
    engine_scheduler_register(PHASE_PRE_RENDER, 100, NULL, "toast_update");
    engine_scheduler_register(PHASE_PRE_RENDER, 200, NULL, "camera_tick");
    engine_scheduler_register(PHASE_PRE_RENDER, 300, NULL, "sprite_anim");
    engine_scheduler_register(PHASE_RENDER, 100, NULL, "render_begin");
    engine_scheduler_register(PHASE_RENDER, 200, NULL, "render_world_prepare");
    engine_scheduler_register(PHASE_RENDER, 300, NULL, "render_world_base");
    engine_scheduler_register(PHASE_RENDER, 400, NULL, "render_world_fx");
    engine_scheduler_register(PHASE_RENDER, 500, NULL, "render_world_sprites");
    engine_scheduler_register(PHASE_RENDER, 600, NULL, "render_world_overlays");
    engine_scheduler_register(PHASE_RENDER, 700, NULL, "render_world_end");
    engine_scheduler_register(PHASE_RENDER, 800, NULL, "render_ui");
    engine_scheduler_register(PHASE_RENDER, 900, NULL, "render_end");
    engine_scheduler_register(PHASE_RENDER, 1000, NULL, "asset_collect");

#if DEBUG_BUILD
    engine_scheduler_register(PHASE_DEBUG, 100, NULL, "debug_binds");
#endif
}

void schedule_systems_game_register_all(void)
{
    engine_scheduler_register(PHASE_INPUT, -95, NULL, "player_controller");
    engine_scheduler_register(PHASE_INPUT, -90, NULL, "grav_gun_input");
    engine_scheduler_register(PHASE_SIM_PRE, 100, NULL, "animation_controller");
    engine_scheduler_register(PHASE_PHYSICS, 90, NULL, "grav_gun_motion");
    engine_scheduler_register(PHASE_PHYSICS, 95, NULL, "conveyor_apply");
    engine_scheduler_register(PHASE_SIM_POST, 105, NULL, "conveyor_update");
    engine_scheduler_register(PHASE_SIM_POST, 110, NULL, "recycle_bins");
    engine_scheduler_register(PHASE_SIM_POST, 115, NULL, "recycle_anim");
    engine_scheduler_register(PHASE_SIM_POST, 120, NULL, "storage_deposit");
    engine_scheduler_register(PHASE_SIM_POST, 130, NULL, "unloader_tick");
    engine_scheduler_register(PHASE_SIM_POST, 150, NULL, "grav_gun_tool");
    engine_scheduler_register(PHASE_SIM_POST, 175, NULL, "grav_gun_charger");
    engine_scheduler_register(PHASE_SIM_POST, 250, NULL, "grav_gun_fx");
    engine_scheduler_register(PHASE_SIM_POST, 295, NULL, "doors_tick");
}

void ecs_register_grav_gun_component_hooks(void)
{
}

void ecs_register_liftable_component_hooks(void)
{
}

void ecs_register_name_component_hooks(void)
{
}

void ecs_register_resource_component_hooks(void) __attribute__((weak));
void ecs_register_resource_component_hooks(void) {}

void debug_str_engine_register_all(void)
{
}

void debug_command_engine_register_all(void)
{
}

void name_entity_map_on_add_component(int idx)
{
    (void)idx;
    g_name_map_add_calls++;
}

void name_entity_map_on_destroy_entity(int idx)
{
    (void)idx;
    g_name_map_destroy_calls++;
}

void fx_lines_clear(void)
{
    g_fx_lines_clear_calls++;
}

void fx_circles_clear(void) {}
void fx_arcs_clear(void) {}

void fx_sprite_anims_tick(float dt)
{
    (void)dt;
}

void fx_entity_shakes_tick(float dt)
{
    (void)dt;
}

bool world_has_map(void)
{
    return true;
}

bool world_tile_anim_disable(int layer_idx, int tx, int ty, bool disable)
{
    g_world_tile_anim_disable_calls++;
    g_world_tile_anim_disable_last_layer = layer_idx;
    g_world_tile_anim_disable_last_tx = tx;
    g_world_tile_anim_disable_last_ty = ty;
    g_world_tile_anim_disable_last_disable = disable;
    return true;
}

void sys_debug_binds(const input_t* in)
{
    (void)in;
}

bool world_resolve_rect_mtv_px(float* io_cx, float* io_cy, float hx, float hy)
{
    (void)io_cx;
    (void)io_cy;
    (void)hx;
    (void)hy;
    g_world_resolve_mtv_calls++;
    return false;
}

int world_subtile_size(void)
{
    return g_world_subtile_size_value;
}

void nav_path_reset(nav_path_t* path)
{
    if (!path) return;
    memset(path, 0, sizeof(*path));
    path->result = NAV_RESULT_INVALID_QUERY;
}

nav_result_t nav_find_path(const nav_query_t* query, nav_path_t* out_path)
{
    (void)query;
    if (!out_path) return NAV_RESULT_INVALID_QUERY;
    nav_path_reset(out_path);
    return NAV_RESULT_INVALID_QUERY;
}

bool world_has_line_of_sight(float x0, float y0, float x1, float y1, float max_range, float hx, float hy)
{
    (void)x0; (void)y0; (void)x1; (void)y1; (void)max_range; (void)hx; (void)hy;
    return true;
}

bool world_is_walkable_rect_px(float cx, float cy, float hx, float hy)
{
    (void)cx; (void)cy; (void)hx; (void)hy;
    return true;
}

bool world_resolve_rect_axis_px(float* io_cx, float* io_cy, float hx, float hy, bool axis_x)
{
    (void)io_cx; (void)io_cy; (void)hx; (void)hy; (void)axis_x;
    return false;
}

const world_map_t* world_get_map(void)
{
    return g_world_get_map_ptr;
}

void world_apply_tile_edits(void)
{
    g_world_apply_edits_calls++;
}

world_door_handle_t world_door_register(const door_tile_xy_t* tile_xy, size_t tile_count)
{
    g_world_door_register_calls++;
    g_world_door_last_count = (int)tile_count;
    if (tile_xy && tile_count <= 4) {
        memcpy(g_world_door_last_tiles, tile_xy, tile_count * sizeof(door_tile_xy_t));
    }
    return 42u;
}

void world_door_unregister(world_door_handle_t handle)
{
    (void)handle;
    g_world_door_unregister_calls++;
}

void door_registry_init(void) {}
void door_registry_shutdown(void) {}
void door_registry_rebuild_connectors(void) {}
void door_registry_add_entity(ecs_entity_t e)
{
    (void)e;
    g_door_registry_add_calls++;
}
void door_registry_remove_entity(ecs_entity_t e)
{
    (void)e;
    g_door_registry_remove_calls++;
}
void door_registry_update_entity(ecs_entity_t e) { (void)e; }

bool door_registry_ready(void) { return false; }
int door_registry_count(void) { return 0; }
uint32_t door_registry_semantic_generation(void) { return 0; }

bool door_registry_get(int connector_id, door_plan_record_t* out)
{
    (void)connector_id;
    if (out) memset(out, 0, sizeof(*out));
    return false;
}

int door_registry_find_connector_for_entity(ecs_entity_t e)
{
    (void)e;
    return -1;
}

bool door_registry_connector_center(int connector_id, float* out_x, float* out_y)
{
    (void)connector_id;
    if (out_x) *out_x = 0.0f;
    if (out_y) *out_y = 0.0f;
    return false;
}

bool door_registry_connector_room_point(int connector_id, room_id_t room_id, float* out_x, float* out_y)
{
    (void)connector_id;
    (void)room_id;
    if (out_x) *out_x = 0.0f;
    if (out_y) *out_y = 0.0f;
    return false;
}

void door_registry_format_connector(int connector_id, char* buf, size_t buf_sz)
{
    (void)connector_id;
    if (buf && buf_sz) buf[0] = '\0';
}

const char* door_registry_plan_state_str(door_plan_state_t s)
{
    (void)s;
    return "?";
}

#if DEBUG_BUILD
void door_registry_debug_set_logging(bool v) { (void)v; }
bool door_registry_debug_get_logging(void) { return false; }
#endif

void ai_hearing_emit_door_event(int connector_id, ecs_entity_t source_entity)
{
    (void)connector_id;
    (void)source_entity;
}

void ai_hearing_emit_noise(float x, float y, location_area_t source_area, int noise_room_hops)
{
    (void)x;
    (void)y;
    (void)source_area;
    (void)noise_room_hops;
}

bool fx_anim_library_spawn(const char* id, gfx_vec2 pos)
{
    (void)id;
    (void)pos;
    return false;
}

bool fx_line_push(gfx_vec2 a, gfx_vec2 b, float width, gfx_color color)
{
    (void)a;
    (void)b;
    (void)width;
    (void)color;
    return false;
}

ecs_entity_t pf_spawn_entity_from_path(const char* prefab_path, const tiled_object_t* obj)
{
    (void)prefab_path;
    (void)obj;
    return ecs_null();
}

bool player_tools_is_selected(player_tool_id_t tool)
{
    (void)tool;
    return false;
}

bool renderer_screen_to_world(float screen_x, float screen_y, float* out_x, float* out_y)
{
    (void)screen_x;
    (void)screen_y;
    if (out_x) *out_x = 0.0f;
    if (out_y) *out_y = 0.0f;
    return false;
}

bool game_manager_should_block_input(void)
{
    return false;
}

location_area_t world_areas_location_at_point(float wx, float wy)
{
    (void)wx;
    (void)wy;
    location_area_t a;
    a.room.type = LOCATION_AREA_TYPE_ROOM;
    a.room.room_id = ROOM_ID_INVALID;
    return a;
}

bool world_areas_room_center(room_id_t room_id, float* out_x, float* out_y)
{
    (void)room_id;
    if (out_x) *out_x = 0.0f;
    if (out_y) *out_y = 0.0f;
    return false;
}

world_areas_point_kind_t world_areas_room_at_point(float wx, float wy, room_id_t* out_room)
{
    (void)wx;
    (void)wy;
    if (out_room) *out_room = ROOM_ID_INVALID;
    return WORLD_AREAS_POINT_OUTSIDE;
}

const world_areas_t* world_areas_get(void)
{
    return NULL;
}

const area_door_t* world_areas_door_at_point(float wx, float wy)
{
    (void)wx;
    (void)wy;
    return NULL;
}

bool world_set_tile_gid(int layer_idx, int tx, int ty, uint32_t raw_gid)
{
    g_world_set_tile_gid_calls++;
    g_world_set_tile_gid_last_layer = layer_idx;
    g_world_set_tile_gid_last_tx = tx;
    g_world_set_tile_gid_last_ty = ty;
    g_world_set_tile_gid_last_gid = raw_gid;
    return true;
}

bool log_would_log(log_level_t lvl)
{
    (void)lvl;
    return true;
}

void log_msg(log_level_t lvl, const log_cat_t* cat, const char* fmt, ...)
{
    (void)cat;
    (void)fmt;
    if (lvl == LOG_LVL_WARN) g_log_warn_calls++;
    if (lvl == LOG_LVL_ERROR) g_log_error_calls++;
}

void camera_tick(float dt)
{
    (void)dt;
}

void ui_toast(float secs, const char* fmt, ...)
{
    (void)secs;
    (void)fmt;
}

void ui_toast_update(float dt)
{
    (void)dt;
}

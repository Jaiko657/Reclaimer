#include "debug_hotkeys_stubs.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "engine/core/asset/asset.h"
#include "engine/services/camera/camera.h"
#include "engine/app/engine_manager/engine_manager.h"
#include "game/ecs/helpers/ecs_storage_helpers.h"
#include "game/ecs/ecs_game.h"
#include "engine/core/logger/logger.h"
#include "engine/renderer/renderer.h"
#include "engine/services/toast/toast.h"
#include "engine/world/world_query.h"
#include "engine/core/input/input.h"

ecs_component_t CMP_POS = 0;
ecs_component_t CMP_VEL = 1;
ecs_component_t CMP_ANIM = 2;
ecs_component_t CMP_SPR = 3;
ecs_component_t CMP_COL = 4;
ecs_component_t CMP_PHYS_BODY = 5;
ecs_component_t CMP_PLAYER = 6;
ecs_component_t CMP_RESOURCE = 7;
ecs_component_t CMP_STORAGE = 8;
ecs_component_t CMP_TRIGGER = 9;
ecs_component_t CMP_BILLBOARD = 10;
ecs_component_t CMP_LIFTABLE = 11;
ecs_component_t CMP_DOOR = 12;

int g_asset_reload_calls = 0;
int g_asset_log_calls = 0;
int g_renderer_ecs_calls = 0;
int g_renderer_phys_calls = 0;
int g_renderer_static_calls = 0;
int g_renderer_triggers_calls = 0;
int g_renderer_fps_calls = 0;
int g_toast_calls = 0;
char g_last_toast[256] = {0};
int g_log_calls = 0;
bool g_engine_reload_world_result = false;
int g_world_tiles_w = 0;
int g_world_tiles_h = 0;
int g_game_storage_counts[RESOURCE_TYPE_COUNT] = {0};
int g_game_storage_capacity = 0;
static bool g_show_ecs_colliders = false;
static bool g_show_phys_colliders = false;
static bool g_show_static_colliders = false;
static bool g_show_triggers = false;
static bool g_show_room_graph = false;
static bool g_show_fps = false;
static bool g_inspect_enabled = false;
static bool g_location_point_enabled = false;
static bool g_nav_cost_probe_enabled = false;
ComponentMask   ecs_mask[ECS_MAX_ENTITIES];
uint32_t        ecs_gen[ECS_MAX_ENTITIES];
uint32_t        ecs_next_gen[ECS_MAX_ENTITIES];
cmp_position_t  cmp_pos[ECS_MAX_ENTITIES];
cmp_velocity_t  cmp_vel[ECS_MAX_ENTITIES];
cmp_anim_t      cmp_anim[ECS_MAX_ENTITIES];
cmp_sprite_t    cmp_spr[ECS_MAX_ENTITIES];
cmp_collider_t  cmp_col[ECS_MAX_ENTITIES];
cmp_phys_body_t cmp_phys_body[ECS_MAX_ENTITIES];
cmp_storage_t   cmp_storage[ECS_MAX_ENTITIES];
cmp_trigger_t   cmp_trigger[ECS_MAX_ENTITIES];
cmp_billboard_t cmp_billboard[ECS_MAX_ENTITIES];
cmp_liftable_t  cmp_liftable[ECS_MAX_ENTITIES];
cmp_door_t      cmp_door[ECS_MAX_ENTITIES];
bool g_ecs_alive[ECS_MAX_ENTITIES];

void debug_hotkeys_stub_reset(void)
{
    g_asset_reload_calls = 0;
    g_asset_log_calls = 0;
    g_renderer_ecs_calls = 0;
    g_renderer_phys_calls = 0;
    g_renderer_static_calls = 0;
    g_renderer_triggers_calls = 0;
    g_renderer_fps_calls = 0;
    g_toast_calls = 0;
    g_last_toast[0] = '\0';
    g_log_calls = 0;
    g_engine_reload_world_result = false;
    g_world_tiles_w = 0;
    g_world_tiles_h = 0;
    for (int i = 0; i < RESOURCE_TYPE_COUNT; ++i) {
        g_game_storage_counts[i] = 0;
    }
    g_game_storage_capacity = 0;
    g_show_ecs_colliders = false;
    g_show_phys_colliders = false;
    g_show_static_colliders = false;
    g_show_triggers = false;
    g_show_room_graph = false;
    g_show_fps = false;
    g_inspect_enabled = false;
    g_location_point_enabled = false;
    g_nav_cost_probe_enabled = false;
    memset(ecs_mask, 0, sizeof(ecs_mask));
    memset(ecs_gen, 0, sizeof(ecs_gen));
    memset(ecs_next_gen, 0, sizeof(ecs_next_gen));
    memset(cmp_pos, 0, sizeof(cmp_pos));
    memset(cmp_vel, 0, sizeof(cmp_vel));
    memset(cmp_anim, 0, sizeof(cmp_anim));
    memset(cmp_spr, 0, sizeof(cmp_spr));
    memset(cmp_col, 0, sizeof(cmp_col));
    memset(cmp_phys_body, 0, sizeof(cmp_phys_body));
    memset(cmp_storage, 0, sizeof(cmp_storage));
    memset(cmp_trigger, 0, sizeof(cmp_trigger));
    memset(cmp_billboard, 0, sizeof(cmp_billboard));
    memset(cmp_liftable, 0, sizeof(cmp_liftable));
    memset(cmp_door, 0, sizeof(cmp_door));
    memset(g_ecs_alive, 0, sizeof(g_ecs_alive));
}

void asset_reload_all(void)
{
    g_asset_reload_calls++;
}

void asset_log_debug(void)
{
    g_asset_log_calls++;
}

void ui_toast(float secs, const char* fmt, ...)
{
    (void)secs;
    g_toast_calls++;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_last_toast, sizeof(g_last_toast), fmt, ap);
    va_end(ap);
}

bool engine_reload_world(void)
{
    return g_engine_reload_world_result;
}

bool renderer_get_ecs_colliders(void) { return g_show_ecs_colliders; }
bool renderer_get_phys_colliders(void) { return g_show_phys_colliders; }
bool renderer_get_static_colliders(void) { return g_show_static_colliders; }
bool renderer_get_triggers(void) { return g_show_triggers; }
bool renderer_get_room_graph(void) { return g_show_room_graph; }
bool renderer_get_areas(void) { return false; }
bool renderer_get_fps_overlay(void) { return g_show_fps; }

bool inspect_tool_get_enabled(void) { return g_inspect_enabled; }
void inspect_tool_on_click(float world_x, float world_y)
{
    (void)world_x;
    (void)world_y;
    g_log_calls++;
}
bool location_point_tool_get_enabled(void) { return g_location_point_enabled; }
void location_point_tool_set_enabled(bool enabled) { g_location_point_enabled = enabled; }
void location_point_tool_on_click(float world_x, float world_y)
{
    (void)world_x;
    (void)world_y;
}
bool nav_cost_probe_get_enabled(void) { return g_nav_cost_probe_enabled; }
void nav_cost_probe_on_click(float world_x, float world_y)
{
    (void)world_x;
    (void)world_y;
}
void screenshot_trigger(void) {}
void screenshot_post_frame(void) {}

void debug_command(const char* command)
{
    if (!command) return;
    if (strcmp(command, "run assets_reload") == 0) { g_asset_reload_calls++; return; }
    if (strcmp(command, "run assets_log") == 0) { g_asset_log_calls++; return; }
    if (strncmp(command, "set show_ecs_colliders ", 23) == 0) {
        g_show_ecs_colliders = command[23] == '1';
        g_renderer_ecs_calls++;
        return;
    }
    if (strncmp(command, "set show_physics_colliders ", 27) == 0) {
        g_show_phys_colliders = command[27] == '1';
        g_renderer_phys_calls++;
        return;
    }
    if (strncmp(command, "set show_static_colliders ", 26) == 0) {
        g_show_static_colliders = command[26] == '1';
        g_renderer_static_calls++;
        return;
    }
    if (strncmp(command, "set show_triggers ", 18) == 0) {
        g_show_triggers = command[18] == '1';
        g_renderer_triggers_calls++;
        return;
    }
    if (strncmp(command, "set show_room_graph ", 20) == 0) {
        g_show_room_graph = command[20] == '1';
        return;
    }
    if (strncmp(command, "set show_fps ", 13) == 0) {
        g_show_fps = command[13] == '1';
        g_renderer_fps_calls++;
        return;
    }
    if (strncmp(command, "set inspect_mode ", 17) == 0) {
        g_inspect_enabled = command[17] == '1';
        return;
    }
}

bool world_size_tiles(int* out_w, int* out_h)
{
    if (out_w) *out_w = g_world_tiles_w;
    if (out_h) *out_h = g_world_tiles_h;
    return true;
}

camera_view_t camera_get_view(void)
{
    camera_view_t view = {0};
    view.zoom = 1.0f;
    return view;
}

bool ecs_storage_get(ecs_entity_t e, int out_counts[RESOURCE_TYPE_COUNT], int* out_capacity)
{
    (void)e;
    if (out_counts) {
        for (int type = 0; type < RESOURCE_TYPE_COUNT; ++type) {
            out_counts[type] = g_game_storage_counts[type];
        }
    }
    if (out_capacity) *out_capacity = g_game_storage_capacity;
    return true;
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
    g_log_calls++;
}

void log_set_sink(log_sink_fn sink)
{
    (void)sink;
}

void log_set_min_level(log_level_t lvl)
{
    (void)lvl;
}

bool ecs_alive_idx(int i)
{
    if (i < 0 || i >= ECS_MAX_ENTITIES) return false;
    return g_ecs_alive[i];
}

int ent_index_checked(ecs_entity_t e)
{
    if (e.idx < 0 || e.idx >= ECS_MAX_ENTITIES) return -1;
    if (!ecs_alive_idx((int)e.idx)) return -1;
    return (int)e.idx;
}

int ent_index_unchecked(ecs_entity_t e)
{
    if (e.idx < 0 || e.idx >= ECS_MAX_ENTITIES) return -1;
    return (int)e.idx;
}

ecs_entity_t handle_from_index(int i)
{
    if (i < 0 || i >= ECS_MAX_ENTITIES) return ecs_null();
    if (!g_ecs_alive[i]) return ecs_null();
    return (ecs_entity_t){ (uint32_t)i, 1 };
}

void ecs_register_component_destroy_hook(ecs_component_t comp, ecs_component_hook_fn fn)
{
    (void)comp;
    (void)fn;
}

void ecs_register_phys_body_create_hook(ecs_component_hook_fn fn)
{
    (void)fn;
}

void ecs_register_render_component_hooks(void) {}
void ecs_register_physics_component_hooks(void) {}
void ecs_register_grav_gun_component_hooks(void) {}
void ecs_register_liftable_component_hooks(void) {}
void ecs_anim_reset_allocator(void) {}

bool renderer_screen_to_world(float screen_x, float screen_y, float* out_x, float* out_y)
{
    if (out_x) *out_x = screen_x;
    if (out_y) *out_y = screen_y;
    return true;
}

bool platform_dir_exists(const char* path)
{
    (void)path;
    return false;
}

bool platform_make_dir(const char* path)
{
    (void)path;
    return false;
}

bool platform_file_exists(const char* path)
{
    (void)path;
    return false;
}

bool platform_take_screenshot(const char* path)
{
    (void)path;
    return false;
}
void ecs_anim_shutdown_allocator(void) {}

// Delegate actual ECS globals/hooks to the real core implementation (linked for debug builds).

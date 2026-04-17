#include "ecs_registration_stubs.h"

#include <string.h>
#include "game/ecs/ecs_game.h"
#include "engine/ecs/ecs_billboards.h"
#include "engine/ecs/ecs_proximity.h"
#include "engine/core/logger/logger.h"
#include "game/game_manager.h"

ecs_component_hook_fn phys_body_create_hook = NULL;
ComponentMask ecs_mask[ECS_MAX_ENTITIES];
uint32_t ecs_gen[ECS_MAX_ENTITIES];
uint32_t ecs_next_gen[ECS_MAX_ENTITIES];
cmp_phys_body_t cmp_phys_body[ECS_MAX_ENTITIES];
cmp_collider_t cmp_col[ECS_MAX_ENTITIES];
cmp_position_t cmp_pos[ECS_MAX_ENTITIES];
cmp_role_t cmp_role[ECS_MAX_ENTITIES];
cmp_acid_emitter_t cmp_acid_emitter[ECS_MAX_ENTITIES];
ecs_component_t CMP_POS = 0;
ecs_component_t CMP_COL = 4;
ecs_component_t CMP_ROLE = 9;
ecs_component_t CMP_ACID_EMITTER = 55;
systems_registration_call_t g_systems_registration_calls[128];
int g_systems_registration_call_count = 0;
int g_systems_init_seq = 0;
int g_ecs_render_hooks_seq = 0;
int g_ecs_physics_hooks_seq = 0;
int g_ecs_grav_gun_hooks_seq = 0;
int g_ecs_liftable_hooks_seq = 0;
static int g_call_seq = 0;

void ecs_registration_stubs_reset(void)
{
    memset(g_systems_registration_calls, 0, sizeof(g_systems_registration_calls));
    g_systems_registration_call_count = 0;
    g_systems_init_seq = 0;
    g_ecs_render_hooks_seq = 0;
    g_ecs_physics_hooks_seq = 0;
    g_ecs_grav_gun_hooks_seq = 0;
    g_ecs_liftable_hooks_seq = 0;
    g_call_seq = 0;
}

void engine_scheduler_init(void)
{
    g_systems_init_seq = ++g_call_seq;
}

void engine_scheduler_register(systems_phase_t phase, int order, systems_fn fn, const char* name)
{
    int seq = ++g_call_seq;
    if (g_systems_registration_call_count < (int)(sizeof(g_systems_registration_calls) /
            sizeof(g_systems_registration_calls[0])))
    {
        int idx = g_systems_registration_call_count++;
        g_systems_registration_calls[idx] = (systems_registration_call_t){
            .phase = phase,
            .order = order,
            .name = name,
            .fn = fn,
            .seq = seq
        };
    }
}

void ecs_init(void) {}

void ecs_shutdown(void) {}

void ecs_register_render_component_hooks(void)
{
    g_ecs_render_hooks_seq = ++g_call_seq;
}

void ecs_register_physics_component_hooks(void)
{
    g_ecs_physics_hooks_seq = ++g_call_seq;
}

void ecs_register_grav_gun_component_hooks(void)
{
    g_ecs_grav_gun_hooks_seq = ++g_call_seq;
}

void ecs_register_liftable_component_hooks(void)
{
    g_ecs_liftable_hooks_seq = ++g_call_seq;
}

void sys_player_controller(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_physics_integrate_impl(float dt)
{
    (void)dt;
}

void sys_player_controller_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_physics_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_anim_controller_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_anim_sprite_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_prox_build_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_billboards_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_room_entity_map_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_visibility_tick_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_recycle_bins_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_recycle_anim_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_grav_gun_input_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_emp_tool_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_noise_maker_input_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_ai_sight_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_noise_maker_tick_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_empable_tick_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_ai_hearing_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_perception_process_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_ai_task_selection_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_ai_task_execution_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_mech_action_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_nav_plan_strategic_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_nav_plan_segment_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_nav_intent_update_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_nav_follow_path_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_grav_gun_tool_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_grav_gun_motion_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_grav_gun_charger_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_conveyor_update_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_conveyor_apply_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_render_begin_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_render_world_prepare_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_render_world_base_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_render_world_fx_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_render_world_sprites_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_render_world_overlays_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_render_world_end_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_render_ui_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_render_end_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_effects_tick_begin_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_grav_gun_fx_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_toast_update_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_camera_tick_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_world_apply_edits_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_awareness_indicator_tick_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_room_tracker_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_game_manager_tick_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_game_manager_present_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_game_manager_input_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_movement_alarm_tick_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_security_system_tick_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_security_system_broadcast_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_security_node_broadcast_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_ai_base_broadcast_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_freecam_integrate_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_nav_target_tool_input_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_game_debug_hotkeys_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_platform_binds_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_asset_collect_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_storage_deposit_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_unloader_tick_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void sys_doors_tick_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

#if DEBUG_BUILD
void sys_debug_binds_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}
#endif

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

void ecs_anim_reset_allocator(void) {}
void ecs_anim_shutdown_allocator(void) {}

void ecs_door_on_destroy(int idx)
{
    (void)idx;
}

void ecs_billboards_clear_filters(void) {}

void ecs_billboards_add_filter(ecs_billboard_filter_fn fn, void* data)
{
    (void)fn;
    (void)data;
}

int ent_index_checked(ecs_entity_t e)
{
    if (e.idx >= ECS_MAX_ENTITIES) return -1;
    if (e.gen == 0u || ecs_gen[e.idx] != e.gen) return -1;
    return (int)e.idx;
}

int ent_index_unchecked(ecs_entity_t e)
{
    return (e.idx < ECS_MAX_ENTITIES) ? (int)e.idx : -1;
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

ecs_prox_iter_t ecs_prox_stay_begin(void)
{
    return (ecs_prox_iter_t){0};
}

bool ecs_prox_stay_next(ecs_prox_iter_t* it, ecs_prox_view_t* out)
{
    (void)it;
    (void)out;
    return false;
}

ecs_prox_iter_t ecs_prox_enter_begin(void)
{
    return (ecs_prox_iter_t){0};
}

bool ecs_prox_enter_next(ecs_prox_iter_t* it, ecs_prox_view_t* out)
{
    (void)it;
    (void)out;
    return false;
}

ecs_prox_iter_t ecs_prox_exit_begin(void)
{
    return (ecs_prox_iter_t){0};
}

bool ecs_prox_exit_next(ecs_prox_iter_t* it, ecs_prox_view_t* out)
{
    (void)it;
    (void)out;
    return false;
}

bool fx_anim_library_spawn(const char* id, gfx_vec2 pos)
{
    (void)id;
    (void)pos;
    return false;
}

void door_registry_set_room_doors_locked(room_id_t room_id, bool locked)
{
    (void)room_id;
    (void)locked;
}

void game_manager_game_over(game_over_reason_t reason)
{
    (void)reason;
}

#define EMPTY_ADAPT(name) void name(float dt, const input_t* in) { (void)dt; (void)in; }

EMPTY_ADAPT(sys_extraction_zone_tick_adapt)
EMPTY_ADAPT(sys_game_level_manager_update_adapt)
EMPTY_ADAPT(sys_ingot_pickup_adapt)
EMPTY_ADAPT(sys_inventory_input_adapt)
EMPTY_ADAPT(sys_item_recycler_adapt)
EMPTY_ADAPT(sys_item_recycler_anim_adapt)
EMPTY_ADAPT(sys_level_portal_tick_adapt)
EMPTY_ADAPT(sys_map_gen_manager_update_adapt)
EMPTY_ADAPT(sys_objective_tracker_adapt)
EMPTY_ADAPT(sys_refiner_anim_adapt)
EMPTY_ADAPT(sys_refiner_deposit_adapt)
EMPTY_ADAPT(sys_refiner_tick_adapt)
EMPTY_ADAPT(sys_repairable_objective_adapt)
EMPTY_ADAPT(sys_upgrade_station_adapt)

#undef EMPTY_ADAPT

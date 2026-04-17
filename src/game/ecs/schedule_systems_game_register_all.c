#include "game/ecs/schedule_systems_game_register_all.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "game/ecs/systems/ecs_nav_plan.h"
// Find wrapper definitions via `SYSTEMS_ADAPT_*(sys_*_adapt`.
// The definitions are in their respective modules.
void sys_map_gen_manager_update_adapt(float dt, const input_t* in);
void sys_game_level_manager_update_adapt(float dt, const input_t* in);
void sys_player_controller_adapt(float dt, const input_t* in);
void sys_nav_intent_update_adapt(float dt, const input_t* in);
void sys_nav_follow_path_adapt(float dt, const input_t* in);
void sys_ai_sight_adapt(float dt, const input_t* in);
void sys_ai_hearing_adapt(float dt, const input_t* in);
void sys_ai_task_selection_adapt(float dt, const input_t* in);
void sys_ai_task_execution_adapt(float dt, const input_t* in);
void sys_mech_action_adapt(float dt, const input_t* in);
void sys_perception_process_adapt(float dt, const input_t* in);
void sys_anim_controller_adapt(float dt, const input_t* in);
void sys_grav_gun_input_adapt(float dt, const input_t* in);
void sys_emp_tool_adapt(float dt, const input_t* in);
void sys_empable_tick_adapt(float dt, const input_t* in);
void sys_noise_maker_input_adapt(float dt, const input_t* in);
void sys_noise_maker_tick_adapt(float dt, const input_t* in);
void sys_movement_alarm_tick_adapt(float dt, const input_t* in);
void sys_grav_gun_tool_adapt(float dt, const input_t* in);
void sys_ingot_pickup_adapt(float dt, const input_t* in);
void sys_grav_gun_motion_adapt(float dt, const input_t* in);
void sys_grav_gun_charger_adapt(float dt, const input_t* in);
void sys_grav_gun_fx_adapt(float dt, const input_t* in);
void sys_conveyor_update_adapt(float dt, const input_t* in);
void sys_conveyor_apply_adapt(float dt, const input_t* in);
void sys_recycle_bins_adapt(float dt, const input_t* in);
void sys_recycle_anim_adapt(float dt, const input_t* in);
void sys_item_recycler_adapt(float dt, const input_t* in);
void sys_item_recycler_anim_adapt(float dt, const input_t* in);
void sys_refiner_deposit_adapt(float dt, const input_t* in);
void sys_refiner_tick_adapt(float dt, const input_t* in);
void sys_refiner_anim_adapt(float dt, const input_t* in);
void sys_storage_deposit_adapt(float dt, const input_t* in);
void sys_unloader_tick_adapt(float dt, const input_t* in);
void sys_repairable_objective_adapt(float dt, const input_t* in);
void sys_objective_tracker_adapt(float dt, const input_t* in);
void sys_upgrade_station_adapt(float dt, const input_t* in);
void sys_inventory_input_adapt(float dt, const input_t* in);
void sys_doors_tick_adapt(float dt, const input_t* in);
void sys_acid_emitter_tick_adapt(float dt, const input_t* in);
void sys_room_tracker_adapt(float dt, const input_t* in);
void sys_level_portal_tick_adapt(float dt, const input_t* in);
void sys_extraction_zone_tick_adapt(float dt, const input_t* in);
void sys_awareness_indicator_tick_adapt(float dt, const input_t* in);
void sys_security_node_broadcast_adapt(float dt, const input_t* in);
void sys_security_system_tick_adapt(float dt, const input_t* in);
void sys_security_system_broadcast_adapt(float dt, const input_t* in);
void sys_game_manager_input_adapt(float dt, const input_t* in);
void sys_game_manager_tick_adapt(float dt, const input_t* in);
void sys_game_manager_present_adapt(float dt, const input_t* in);
#if DEBUG_BUILD
    void sys_freecam_integrate_adapt(float dt, const input_t* in);
    void sys_nav_target_tool_input_adapt(float dt, const input_t* in);
    void sys_game_debug_hotkeys_adapt(float dt, const input_t* in);
#endif

void schedule_systems_game_register_all(void)
{
    engine_scheduler_register(PHASE_SIM_PRE, 0, sys_map_gen_manager_update_adapt, "map_gen_manager_update");
    engine_scheduler_register(PHASE_SIM_PRE, 10, sys_game_level_manager_update_adapt, "game_level_manager_update");
    engine_scheduler_register(PHASE_INPUT, -100, sys_game_manager_input_adapt, "game_manager_input");
    engine_scheduler_register(PHASE_INPUT, -95, sys_player_controller_adapt, "player_controller");
    engine_scheduler_register(PHASE_INPUT, -90, sys_grav_gun_input_adapt, "grav_gun_input");
    engine_scheduler_register(PHASE_INPUT, -89, sys_emp_tool_adapt, "emp_tool");
    engine_scheduler_register(PHASE_INPUT, -89, sys_noise_maker_input_adapt, "noise_maker_input");
#if DEBUG_BUILD
    engine_scheduler_register(PHASE_INPUT, -85, sys_nav_target_tool_input_adapt, "nav_target_tool_input");
#endif

    /* AI flow each tick:
       1. Sensors emit perception events.
       2. perception_process folds events into persistent facts.
       3. task_selection chooses the active task from facts + role.
       4. task_execution advances that task and marks completion. */
    engine_scheduler_register(PHASE_PHYSICS, 55, sys_ai_sight_adapt, "ai_sight_perception");
    engine_scheduler_register(PHASE_PHYSICS, 56, sys_game_manager_tick_adapt, "game_manager_tick");
    engine_scheduler_register(PHASE_PHYSICS, 56, sys_noise_maker_tick_adapt, "noise_maker_tick");
    engine_scheduler_register(PHASE_PHYSICS, 56, sys_empable_tick_adapt, "empable_tick");
    engine_scheduler_register(PHASE_PHYSICS, 56, sys_security_system_tick_adapt, "security_system_tick");
    engine_scheduler_register(PHASE_PHYSICS, 57, sys_ai_hearing_adapt, "ai_hearing_perception");
    engine_scheduler_register(PHASE_PHYSICS, 57, sys_movement_alarm_tick_adapt, "movement_alarm_tick");
    engine_scheduler_register(PHASE_PHYSICS, 58, sys_perception_process_adapt, "ai_perception_process");
    engine_scheduler_register(PHASE_PHYSICS, 59, sys_security_node_broadcast_adapt, "security_node_broadcast");
    engine_scheduler_register(PHASE_PHYSICS, 60, sys_security_system_broadcast_adapt, "security_system_broadcast");
    engine_scheduler_register(PHASE_PHYSICS, 61, sys_ai_task_selection_adapt, "ai_task_selection");
    engine_scheduler_register(PHASE_PHYSICS, 62, sys_ai_task_execution_adapt, "ai_task_execution");
    engine_scheduler_register(PHASE_PHYSICS, 63, sys_mech_action_adapt, "mech_action");
    engine_scheduler_register(PHASE_PHYSICS, 64, sys_nav_plan_strategic_adapt, "nav_plan_strategic");
    engine_scheduler_register(PHASE_PHYSICS, 65, sys_nav_plan_segment_adapt, "nav_plan_segment");
    engine_scheduler_register(PHASE_PHYSICS, 75, sys_nav_intent_update_adapt, "nav_intent_update");
    engine_scheduler_register(PHASE_PHYSICS, 80, sys_nav_follow_path_adapt, "nav_follow_path");
    engine_scheduler_register(PHASE_PHYSICS, 85, sys_anim_controller_adapt, "animation_controller");
    engine_scheduler_register(PHASE_PHYSICS, 90, sys_grav_gun_motion_adapt, "grav_gun_motion");
    engine_scheduler_register(PHASE_PHYSICS, 95, sys_conveyor_apply_adapt, "conveyor_apply");

#if DEBUG_BUILD
    engine_scheduler_register(PHASE_PHYSICS, 100, sys_freecam_integrate_adapt, "freecam_integrate");
    engine_scheduler_register(PHASE_DEBUG, 110, sys_game_debug_hotkeys_adapt, "game_debug_hotkeys");
#endif

    engine_scheduler_register(PHASE_PRE_RENDER, 5, sys_awareness_indicator_tick_adapt, "awareness_indicator_tick");
    engine_scheduler_register(PHASE_PRE_RENDER, 150, sys_game_manager_present_adapt, "game_manager_present");
    engine_scheduler_register(PHASE_SIM_POST, 50,  sys_room_tracker_adapt,   "room_tracker");
    engine_scheduler_register(PHASE_SIM_POST, 102, sys_level_portal_tick_adapt, "level_portal_tick");
    engine_scheduler_register(PHASE_SIM_POST, 103, sys_extraction_zone_tick_adapt, "extraction_zone_tick");
    engine_scheduler_register(PHASE_SIM_POST, 105, sys_conveyor_update_adapt, "conveyor_update");
    engine_scheduler_register(PHASE_SIM_POST, 110, sys_recycle_bins_adapt, "recycle_bins");
    engine_scheduler_register(PHASE_SIM_POST, 113, sys_item_recycler_adapt, "item_recycler");
    engine_scheduler_register(PHASE_SIM_POST, 114, sys_refiner_deposit_adapt, "refiner_deposit");
    engine_scheduler_register(PHASE_SIM_POST, 115, sys_recycle_anim_adapt, "recycle_anim");
    engine_scheduler_register(PHASE_SIM_POST, 116, sys_item_recycler_anim_adapt, "item_recycler_anim");
    engine_scheduler_register(PHASE_SIM_POST, 117, sys_refiner_anim_adapt, "refiner_anim");
    engine_scheduler_register(PHASE_SIM_POST, 118, sys_refiner_tick_adapt, "refiner_tick");
    engine_scheduler_register(PHASE_SIM_POST, 120, sys_storage_deposit_adapt, "storage_deposit");
    engine_scheduler_register(PHASE_SIM_POST, 130, sys_unloader_tick_adapt, "unloader_tick");
    engine_scheduler_register(PHASE_SIM_POST, 132, sys_repairable_objective_adapt, "repairable_objective");
    engine_scheduler_register(PHASE_SIM_POST, 134, sys_upgrade_station_adapt, "upgrade_station");
    engine_scheduler_register(PHASE_SIM_POST, 200, sys_objective_tracker_adapt, "objective_tracker");
    engine_scheduler_register(PHASE_SIM_POST, 250, sys_inventory_input_adapt, "inventory_input");
    engine_scheduler_register(PHASE_SIM_POST, 150, sys_grav_gun_tool_adapt, "grav_gun_tool");
    engine_scheduler_register(PHASE_SIM_POST, 155, sys_ingot_pickup_adapt, "ingot_pickup");
    engine_scheduler_register(PHASE_SIM_POST, 175, sys_grav_gun_charger_adapt, "grav_gun_charger");
    engine_scheduler_register(PHASE_SIM_POST, 250, sys_grav_gun_fx_adapt, "grav_gun_fx");
    engine_scheduler_register(PHASE_SIM_POST, 295, sys_doors_tick_adapt, "doors_tick");
    engine_scheduler_register(PHASE_SIM_POST, 300, sys_acid_emitter_tick_adapt, "acid_emitter_tick");
}

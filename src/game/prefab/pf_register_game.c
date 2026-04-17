#include "game/prefab/pf_register_game.h"

#include "engine/prefab/registry/pf_registry.h"
#include "game/prefab/pf_components_game.h"

// Register all game related prefabs parsing ops for each game component
void pf_components_game_register_all(void)
{
    pf_register_set(pf_component_ai_sight_ops());
    pf_register_set(pf_component_ai_hearing_ops());
    pf_register_set(pf_component_ai_patrol_ops());
    pf_register_set(pf_component_role_ops());
    pf_register_set(pf_component_ai_task_ops());
    pf_register_set(pf_component_security_node_ops());
    pf_register_set(pf_component_mech_action_ops());
    pf_register_set(pf_component_tardas_ops());
    pf_register_set(pf_component_ai_facts_ops());
    pf_register_set(pf_component_perception_inbox_ops());
    pf_register_set(pf_component_nav_intent_ops());
    pf_register_set(pf_component_nav_plan_ops());
    pf_register_set(pf_component_level_portal_ops());
    pf_register_set(pf_component_opens_door_ops());
    pf_register_set(pf_component_resource_ops());
    pf_register_set(pf_component_item_ops());
    pf_register_set(pf_component_storage_ops());
    pf_register_set(pf_component_recycle_bin_ops());
    pf_register_set(pf_component_repairable_objective_ops());
    pf_register_set(pf_component_objective_tracker_ops());
    pf_register_set(pf_component_upgrade_station_ops());
    pf_register_set(pf_component_item_recycler_ops());
    pf_register_set(pf_component_refiner_ops());
    pf_register_set(pf_component_liftable_ops());
    pf_register_set(pf_component_conveyor_ops());
    pf_register_set(pf_component_door_ops());
    pf_register_set(pf_component_grav_gun_ops());
    pf_register_set(pf_component_noise_maker_ops());
    pf_register_set(pf_component_gun_charger_ops());
    pf_register_set(pf_component_unpacker_ops());
    pf_register_set(pf_component_unloader_ops());
    pf_register_set(pf_component_acid_emitter_ops());
    pf_register_set(pf_component_movement_alarm_ops());
    pf_register_set(pf_component_security_system_ops());
    pf_register_set(pf_component_extraction_zone_ops());
}

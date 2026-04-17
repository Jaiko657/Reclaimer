#include "game/ecs/ecs_components_game_register_all.h"

void ecs_component_nav_intent_register(void); // from ecs_component_nav_intent.c
void ecs_component_nav_plan_register(void); // from ecs_component_nav_plan.c
void ecs_component_ai_facts_register(void); // from ecs_component_ai_facts.c
void ecs_component_ai_sight_register(void); // from ecs_component_ai_sight.c
void ecs_component_ai_hearing_register(void); // from ecs_component_ai_hearing.c
void ecs_component_ai_patrol_register(void); // from ecs_component_ai_patrol.c
void ecs_component_role_register(void); // from ecs_component_ai_role.c
void ecs_component_ai_task_register(void); // from ecs_component_ai_task.c
void ecs_component_security_node_register(void); // from ecs_component_ai_base.c
void ecs_component_mech_action_register(void); // from ecs_component_mech_action.c
void ecs_component_tardas_register(void); // from ecs_component_tardas.c
void ecs_component_opens_door_register(void); // from ecs_component_opens_door.c
void ecs_component_resource_register(void); // from ecs_component_resource.c
void ecs_component_item_register(void); // from ecs_component_item.c
void ecs_component_storage_register(void); // from ecs_component_storage.c
void ecs_component_recycle_bin_register(void); // from ecs_component_recycle_bin.c
void ecs_component_repairable_objective_register(void); // from ecs_component_repairable_objective.c
void ecs_component_objective_tracker_register(void); // from ecs_component_objective_tracker.c
void ecs_component_upgrade_station_register(void); // from ecs_component_upgrade_station.c
void ecs_component_item_recycler_register(void); // from ecs_component_item_recycler.c
void ecs_component_refiner_register(void); // from ecs_component_refiner.c
void ecs_component_liftable_register(void); // from ecs_component_liftable.c
void ecs_component_conveyor_register(void); // from ecs_component_conveyor.c
void ecs_component_conveyor_rider_register(void); // from ecs_component_conveyor_rider.c
void ecs_component_doors_register(void); // from ecs_component_doors.c
void ecs_component_grav_gun_register(void); // from ecs_component_grav_gun.c
void ecs_component_gun_charger_register(void); // from ecs_component_gun_charger.c
void ecs_component_empable_register(void); // from ecs_component_empable.c
void ecs_component_noise_maker_register(void); // from ecs_component_noise_maker.c
void ecs_component_unpacker_register(void); // from ecs_component_unpacker.c
void ecs_component_unloader_register(void); // from ecs_component_unloader.c
void ecs_component_perception_inbox_register(void); // from ecs_component_perception_inbox.c
void ecs_component_acid_emitter_register(void); // from ecs_component_acid_emitter.c
void ecs_component_level_portal_register(void); // from ecs_component_level_portal.c
void ecs_component_movement_alarm_register(void); // from ecs_component_movement_alarm.c
void ecs_component_extraction_zone_register(void); // from ecs_component_extraction_zone.c
void ecs_component_security_system_register(void); // from ecs_component_security_computer.c

void ecs_components_game_register_all(void)
{
    ecs_component_nav_intent_register();
    ecs_component_nav_plan_register();
    ecs_component_ai_facts_register();
    ecs_component_ai_sight_register();
    ecs_component_ai_hearing_register();
    ecs_component_ai_patrol_register();
    ecs_component_role_register();
    ecs_component_ai_task_register();
    ecs_component_security_node_register();
    ecs_component_mech_action_register();
    ecs_component_tardas_register();
    ecs_component_opens_door_register();
    ecs_component_resource_register();
    ecs_component_item_register();
    ecs_component_storage_register();
    ecs_component_recycle_bin_register();
    ecs_component_repairable_objective_register();
    ecs_component_objective_tracker_register();
    ecs_component_upgrade_station_register();
    ecs_component_item_recycler_register();
    ecs_component_refiner_register();
    ecs_component_liftable_register();
    ecs_component_conveyor_register();
    ecs_component_conveyor_rider_register();
    ecs_component_doors_register();
    ecs_component_grav_gun_register();
    ecs_component_gun_charger_register();
    ecs_component_empable_register();
    ecs_component_noise_maker_register();
    ecs_component_unpacker_register();
    ecs_component_unloader_register();
    ecs_component_perception_inbox_register();
    ecs_component_acid_emitter_register();
    ecs_component_level_portal_register();
    ecs_component_movement_alarm_register();
    ecs_component_security_system_register();
    ecs_component_extraction_zone_register();
}

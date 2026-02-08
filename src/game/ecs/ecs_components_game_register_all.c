#include "game/ecs/ecs_components_game_register_all.h"

void ecs_component_player_register(void); // from ecs_component_player.c
void ecs_component_nav_intent_register(void); // from ecs_component_nav_intent.c
void ecs_component_ai_chaser_register(void); // from ecs_component_ai_chaser.c
void ecs_component_resource_register(void); // from ecs_component_resource.c
void ecs_component_storage_register(void); // from ecs_component_storage.c
void ecs_component_recycle_bin_register(void); // from ecs_component_recycle_bin.c
void ecs_component_liftable_register(void); // from ecs_component_liftable.c
void ecs_component_conveyor_register(void); // from ecs_component_conveyor.c
void ecs_component_conveyor_rider_register(void); // from ecs_component_conveyor_rider.c
void ecs_component_doors_register(void); // from ecs_component_doors.c
void ecs_component_grav_gun_register(void); // from ecs_component_grav_gun.c
void ecs_component_gun_charger_register(void); // from ecs_component_gun_charger.c
void ecs_component_unpacker_register(void); // from ecs_component_unpacker.c
void ecs_component_unloader_register(void); // from ecs_component_unloader.c

void ecs_components_game_register_all(void)
{
    ecs_component_player_register();
    ecs_component_nav_intent_register();
    ecs_component_ai_chaser_register();
    ecs_component_resource_register();
    ecs_component_storage_register();
    ecs_component_recycle_bin_register();
    ecs_component_liftable_register();
    ecs_component_conveyor_register();
    ecs_component_conveyor_rider_register();
    ecs_component_doors_register();
    ecs_component_grav_gun_register();
    ecs_component_gun_charger_register();
    ecs_component_unpacker_register();
    ecs_component_unloader_register();
}

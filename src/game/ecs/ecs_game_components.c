#include "game/ecs/ecs_game_components.h"

ecs_component_t CMP_PLAYER;
ecs_component_t CMP_RESOURCE;
ecs_component_t CMP_STORAGE;
ecs_component_t CMP_RECYCLE_BIN;
ecs_component_t CMP_LIFTABLE;
ecs_component_t CMP_CONVEYOR;
ecs_component_t CMP_CONVEYOR_RIDER;
ecs_component_t CMP_DOOR;
ecs_component_t CMP_GRAV_GUN;
ecs_component_t CMP_GUN_CHARGER;
ecs_component_t CMP_UNPACKER;
ecs_component_t CMP_UNLOADER;

void ecs_game_register_components(void)
{
    CMP_PLAYER = ecs_component_register("PLAYER");
    CMP_RESOURCE = ecs_component_register("RESOURCE");
    CMP_STORAGE = ecs_component_register("STORAGE");
    CMP_RECYCLE_BIN = ecs_component_register("RECYCLE_BIN");
    CMP_LIFTABLE = ecs_component_register("LIFTABLE");
    CMP_CONVEYOR = ecs_component_register("CONVEYOR");
    CMP_CONVEYOR_RIDER = ecs_component_register("CONVEYOR_RIDER");
    CMP_DOOR = ecs_component_register("DOOR");
    CMP_GRAV_GUN = ecs_component_register("GRAV_GUN");
    CMP_GUN_CHARGER = ecs_component_register("GUN_CHARGER");
    CMP_UNPACKER = ecs_component_register("UNPACKER");
    CMP_UNLOADER = ecs_component_register("UNLOADER");
}

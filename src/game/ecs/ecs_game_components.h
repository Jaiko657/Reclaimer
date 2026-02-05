#pragma once

#include "engine/ecs/ecs_registry.h"

extern ecs_component_t CMP_PLAYER;
extern ecs_component_t CMP_RESOURCE;
extern ecs_component_t CMP_STORAGE;
extern ecs_component_t CMP_RECYCLE_BIN;
extern ecs_component_t CMP_LIFTABLE;
extern ecs_component_t CMP_CONVEYOR;
extern ecs_component_t CMP_CONVEYOR_RIDER;
extern ecs_component_t CMP_DOOR;
extern ecs_component_t CMP_GRAV_GUN;
extern ecs_component_t CMP_GUN_CHARGER;
extern ecs_component_t CMP_UNPACKER;
extern ecs_component_t CMP_UNLOADER;

void ecs_game_register_components(void);

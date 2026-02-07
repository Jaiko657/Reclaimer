#include "game/ecs/ecs_game.h"

ecs_component_t CMP_CONVEYOR_RIDER;
cmp_conveyor_rider_t cmp_conveyor_rider[ECS_MAX_ENTITIES];

void ecs_component_conveyor_rider_register(void)
{
    CMP_CONVEYOR_RIDER = ecs_component_register("CONVEYOR_RIDER");
}

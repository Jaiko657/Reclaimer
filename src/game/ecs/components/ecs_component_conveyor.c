#include "game/ecs/ecs_game.h"

ecs_component_t CMP_CONVEYOR;
cmp_conveyor_t cmp_conveyor[ECS_MAX_ENTITIES];

void ecs_component_conveyor_register(void)
{
    CMP_CONVEYOR = ecs_component_register("CONVEYOR");
}

void cmp_add_conveyor(ecs_entity_t e, facing_t direction, float speed, bool block_player_input)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    cmp_conveyor[i] = (cmp_conveyor_t){
        .direction = direction,
        .speed = speed,
        .block_player_input = block_player_input
    };
    ecs_mask[i] |= CMP_MASK(CMP_CONVEYOR);
}

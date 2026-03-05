#include "game/ecs/ecs_game.h"

ecs_component_t CMP_PLAYER;
cmp_player_t cmp_player[ECS_MAX_ENTITIES];

void ecs_component_player_register(void)
{
    CMP_PLAYER = ecs_component_register("PLAYER");
}

void cmp_add_player(ecs_entity_t e)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    cmp_player[i] = (cmp_player_t){
        .held_gun = ecs_null(),
        .held_liftable = ecs_null(),
        .currently_holding = PLAYER_HOLDING_NOTHING
    };
    ecs_mask[i] |= CMP_MASK(CMP_PLAYER);
}

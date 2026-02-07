#include "game/ecs/ecs_game.h"

ecs_component_t CMP_UNPACKER;
cmp_unpacker_t cmp_unpacker[ECS_MAX_ENTITIES];

void ecs_component_unpacker_register(void)
{
    CMP_UNPACKER = ecs_component_register("UNPACKER");
}

void cmp_add_unpacker(ecs_entity_t e)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    cmp_unpacker[i] = (cmp_unpacker_t){
        .ready = true,
        .spawned_entity = ecs_null()
    };
    ecs_mask[i] |= CMP_MASK(CMP_UNPACKER);
}

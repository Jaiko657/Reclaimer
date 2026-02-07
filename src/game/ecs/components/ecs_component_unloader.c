#include "game/ecs/ecs_game.h"

ecs_component_t CMP_UNLOADER;
cmp_unloader_t cmp_unloader[ECS_MAX_ENTITIES];

void ecs_component_unloader_register(void)
{
    CMP_UNLOADER = ecs_component_register("UNLOADER");
}

void cmp_add_unloader(ecs_entity_t e, ecs_entity_t unpacker_handle)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    cmp_unloader[i] = (cmp_unloader_t){
        .unpacker_handle = unpacker_handle
    };
    ecs_mask[i] |= CMP_MASK(CMP_UNLOADER);
}

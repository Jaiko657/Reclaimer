#include "game/ecs/ecs_game.h"

ecs_component_t CMP_RECYCLE_BIN;
cmp_recycle_bin_t cmp_recycle_bin[ECS_MAX_ENTITIES];

void ecs_component_recycle_bin_register(void)
{
    CMP_RECYCLE_BIN = ecs_component_register("RECYCLE_BIN");
}

void cmp_add_recycle_bin(ecs_entity_t e, resource_type_t type)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    cmp_recycle_bin[i] = (cmp_recycle_bin_t){ .type = type, .storage = ecs_null() };
    ecs_mask[i] |= CMP_MASK(CMP_RECYCLE_BIN);
}

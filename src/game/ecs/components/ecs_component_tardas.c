#include "game/ecs/ecs_game.h"

ecs_component_t CMP_TARDAS;

void ecs_component_tardas_register(void)
{
    CMP_TARDAS = ecs_component_register("TARDAS");
}

void cmp_add_tardas(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    ecs_mask[idx] |= CMP_MASK(CMP_TARDAS);
}

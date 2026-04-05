#include "game/ecs/ecs_game.h"

ecs_component_t CMP_ITEM_RECYCLER;
cmp_item_recycler_t cmp_item_recycler[ECS_MAX_ENTITIES];

void ecs_component_item_recycler_register(void)
{
    CMP_ITEM_RECYCLER = ecs_component_register("ITEM_RECYCLER");
}

void cmp_add_item_recycler(ecs_entity_t e, float output_x, float output_y)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    cmp_item_recycler[idx] = (cmp_item_recycler_t){ .output_x = output_x, .output_y = output_y };
    ecs_mask[idx] |= CMP_MASK(CMP_ITEM_RECYCLER);
}

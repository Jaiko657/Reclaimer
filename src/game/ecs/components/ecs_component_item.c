#include "game/ecs/ecs_game.h"

ecs_component_t CMP_ITEM;
item_type_t cmp_item_type[ECS_MAX_ENTITIES];

static void ecs_item_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_item_type[idx] = ITEM_TYPE_PIPE_SEGMENT;
}

void ecs_component_item_register(void)
{
    CMP_ITEM = ecs_component_register("ITEM");
    ecs_register_component_destroy_hook(CMP_ITEM, ecs_item_on_destroy);
}

void cmp_add_item(ecs_entity_t e, item_type_t type)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    if (type < 0 || type >= ITEM_TYPE_COUNT) type = ITEM_TYPE_PIPE_SEGMENT;
    cmp_item_type[idx] = type;
    ecs_mask[idx] |= CMP_MASK(CMP_ITEM);
}

#include "game/ecs/ecs_game.h"

ecs_component_t CMP_OPENS_DOOR;

static void ecs_opens_door_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    /* Tag component - nothing to clean up */
}

void ecs_component_opens_door_register(void)
{
    CMP_OPENS_DOOR = ecs_component_register("OPENS_DOOR");
    ecs_register_component_destroy_hook(CMP_OPENS_DOOR, ecs_opens_door_on_destroy);
}

void cmp_add_opens_door(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    ecs_mask[idx] |= CMP_MASK(CMP_OPENS_DOOR);
}

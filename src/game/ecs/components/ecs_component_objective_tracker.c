#include "game/ecs/ecs_game.h"

ecs_component_t CMP_OBJECTIVE_TRACKER;
cmp_objective_tracker_t cmp_objective_tracker[ECS_MAX_ENTITIES];

void ecs_component_objective_tracker_register(void)
{
    CMP_OBJECTIVE_TRACKER = ecs_component_register("OBJECTIVE_TRACKER");
}

void cmp_add_objective_tracker(ecs_entity_t e)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    cmp_objective_tracker[i] = (cmp_objective_tracker_t){ .last_fixed_count = 0 };
    ecs_mask[i] |= CMP_MASK(CMP_OBJECTIVE_TRACKER);
}

#include "game/ecs/ecs_game.h"

ecs_component_t CMP_EMPABLE;
cmp_empable_t cmp_empable[ECS_MAX_ENTITIES];

void ecs_component_empable_register(void)
{
    CMP_EMPABLE = ecs_component_register("EMPABLE");
}

void cmp_add_empable(ecs_entity_t e)
{
    int i = ent_index_checked(e);
    if (i < 0) return;

    cmp_empable[i] = (cmp_empable_t){
        .disabled_timer = 0.0f,
        .flash_timer = 0.0f,
        .static_fx_timer_sec = 0.0f,
    };
    ecs_mask[i] |= CMP_MASK(CMP_EMPABLE);
}

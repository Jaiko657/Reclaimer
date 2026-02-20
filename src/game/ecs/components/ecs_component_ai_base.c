#include "game/ecs/ecs_game.h"

ecs_component_t CMP_AI_BASE;
cmp_ai_base_t cmp_ai_base[ECS_MAX_ENTITIES];

static void ecs_ai_base_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_ai_base[idx] = (cmp_ai_base_t){0};
}

void ecs_component_ai_base_register(void)
{
    CMP_AI_BASE = ecs_component_register("AI_BASE");
    ecs_register_component_destroy_hook(CMP_AI_BASE, ecs_ai_base_on_destroy);
}

void cmp_add_ai_base(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    cmp_ai_base[idx] = (cmp_ai_base_t){
        .mech_name = {0},
        .mech_handle = {0},
    };

    ecs_mask[idx] |= CMP_MASK(CMP_AI_BASE);
    cmp_add_perception_inbox(e);
}

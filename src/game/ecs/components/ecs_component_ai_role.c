#include "game/ecs/ecs_game.h"

ecs_component_t CMP_AI_ROLE;
cmp_ai_role_t cmp_ai_role[ECS_MAX_ENTITIES];

static void ecs_ai_role_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_ai_role[idx] = (cmp_ai_role_t){0};
}

void ecs_component_ai_role_register(void)
{
    CMP_AI_ROLE = ecs_component_register("AI_ROLE");
    ecs_register_component_destroy_hook(CMP_AI_ROLE, ecs_ai_role_on_destroy);
}

void cmp_add_ai_role(ecs_entity_t e, ai_role_t role)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    cmp_ai_role[idx] = (cmp_ai_role_t){
        .role = role,
    };
    ecs_mask[idx] |= CMP_MASK(CMP_AI_ROLE);
}

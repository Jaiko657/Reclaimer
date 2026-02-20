#include "game/ecs/ecs_game.h"

ecs_component_t CMP_AI_SIGHT;
cmp_ai_sight_t cmp_ai_sight[ECS_MAX_ENTITIES];

static void ecs_ai_sight_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_ai_sight[idx] = (cmp_ai_sight_t){0};
}

void ecs_component_ai_sight_register(void)
{
    CMP_AI_SIGHT = ecs_component_register("AI_SIGHT");
    ecs_register_component_destroy_hook(CMP_AI_SIGHT, ecs_ai_sight_on_destroy);
}

void cmp_add_ai_sight(ecs_entity_t e, float sight_range, float sight_fov_deg, bool room_chase, ComponentMask target_mask)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    if (sight_range < 0.0f) sight_range = 0.0f;
    if (sight_fov_deg <= 0.0f) sight_fov_deg = 0.0f;

    cmp_ai_sight[idx] = (cmp_ai_sight_t){
        .sight_range = sight_range,
        .sight_fov_deg = sight_fov_deg,
        .room_chase = room_chase,
        .target_mask = target_mask,
    };
    ecs_mask[idx] |= CMP_MASK(CMP_AI_SIGHT);
}

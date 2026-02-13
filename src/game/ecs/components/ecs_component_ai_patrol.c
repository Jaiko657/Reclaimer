#include "game/ecs/ecs_game.h"

ecs_component_t CMP_AI_PATROL;
cmp_ai_patrol_t cmp_ai_patrol[ECS_MAX_ENTITIES];

static void ecs_ai_patrol_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_ai_patrol[idx] = (cmp_ai_patrol_t){0};
}

void ecs_component_ai_patrol_register(void)
{
    CMP_AI_PATROL = ecs_component_register("AI_PATROL");
    ecs_register_component_destroy_hook(CMP_AI_PATROL, ecs_ai_patrol_on_destroy);
}

void cmp_add_ai_patrol(ecs_entity_t e, int patrol_hops, float patrol_pause_min_sec, float patrol_pause_max_sec)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    if (patrol_hops < 0) patrol_hops = 0;
    if (patrol_pause_min_sec < 0.0f) patrol_pause_min_sec = 0.0f;
    if (patrol_pause_max_sec < patrol_pause_min_sec) patrol_pause_max_sec = patrol_pause_min_sec;

    cmp_ai_patrol[idx] = (cmp_ai_patrol_t){
        .patrol_hops = patrol_hops,
        .patrol_pause_min_sec = patrol_pause_min_sec,
        .patrol_pause_max_sec = patrol_pause_max_sec,
    };
    ecs_mask[idx] |= CMP_MASK(CMP_AI_PATROL);
}

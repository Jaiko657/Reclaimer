#include "game/ecs/ecs_game.h"

ecs_component_t CMP_AI_CHASER;
cmp_ai_chaser_t cmp_ai_chaser[ECS_MAX_ENTITIES];

static void ecs_ai_chaser_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_ai_chaser[idx] = (cmp_ai_chaser_t){0};
}

void ecs_component_ai_chaser_register(void)
{
    CMP_AI_CHASER = ecs_component_register("AI_CHASER");
    ecs_register_component_destroy_hook(CMP_AI_CHASER, ecs_ai_chaser_on_destroy);
}

void cmp_add_ai_chaser(ecs_entity_t e, float sight_range, float move_speed, float spot_delay_sec, float arrival_radius)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    if (sight_range < 0.0f) sight_range = 0.0f;
    if (move_speed < 0.0f) move_speed = 0.0f;
    if (spot_delay_sec < 0.0f) spot_delay_sec = 0.0f;
    if (arrival_radius < 0.0f) arrival_radius = 0.0f;

    cmp_ai_chaser[idx] = (cmp_ai_chaser_t){
        .sight_range = sight_range,
        .move_speed = move_speed,
        .spot_delay_sec = spot_delay_sec,
        .arrival_radius = arrival_radius,
        .state = AI_CHASER_STATE_IDLE,
        .home_initialized = false,
    };
    ecs_mask[idx] |= CMP_MASK(CMP_AI_CHASER);
}

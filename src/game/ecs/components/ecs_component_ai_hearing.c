#include "game/ecs/ecs_game.h"

ecs_component_t CMP_AI_HEARING;
cmp_ai_hearing_t cmp_ai_hearing[ECS_MAX_ENTITIES];

static void ecs_ai_hearing_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_ai_hearing[idx] = (cmp_ai_hearing_t){0};
}

void ecs_component_ai_hearing_register(void)
{
    CMP_AI_HEARING = ecs_component_register("AI_HEARING");
    ecs_register_component_destroy_hook(CMP_AI_HEARING, ecs_ai_hearing_on_destroy);
}

void cmp_add_ai_hearing(ecs_entity_t e, float hearing_range, bool hear_doors,
                        float hear_doors_radius, uint32_t hear_door_source_mask)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    if (hearing_range < 0.0f) hearing_range = 0.0f;
    if (hear_doors_radius < 0.0f) hear_doors_radius = 0.0f;
    if (hear_door_source_mask == 0u) {
        hear_door_source_mask = AI_HEARING_SOURCE_ALL;
    }

    cmp_ai_hearing[idx] = (cmp_ai_hearing_t){
        .hearing_range = hearing_range,
        .hear_doors = hear_doors,
        .hear_doors_radius = hear_doors_radius,
        .hear_door_source_mask = hear_door_source_mask,
    };
    ecs_mask[idx] |= CMP_MASK(CMP_AI_HEARING);
}

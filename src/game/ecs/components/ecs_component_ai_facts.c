#include "game/ecs/ecs_game.h"
#include "game/services/navigation/location_point.h"

ecs_component_t CMP_AI_FACTS;
cmp_ai_facts_t cmp_ai_facts[ECS_MAX_ENTITIES];

static void ecs_ai_facts_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_ai_facts[idx] = (cmp_ai_facts_t){0};
}

void ecs_component_ai_facts_register(void)
{
    CMP_AI_FACTS = ecs_component_register("AI_FACTS");
    ecs_register_component_destroy_hook(CMP_AI_FACTS, ecs_ai_facts_on_destroy);
}

void cmp_add_ai_facts(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    cmp_ai_facts[idx] = (cmp_ai_facts_t){
        .sight = {
            .visible_now = false,
            .visible_target_loc = location_point_invalid(),
            .has_last_seen = false,
            .last_seen_loc = location_point_invalid(),
            .time_since_last_seen_sec = 0.0f,
        },
        .hearing = {
            .heard_now = false,
            .heard_loc = location_point_invalid(),
            .has_last_heard = false,
            .last_heard_loc = location_point_invalid(),
            .time_since_last_heard_sec = 0.0f,
        },
        .report = {
            .reported_now = false,
            .report_loc = location_point_invalid(),
            .has_last_report = false,
            .last_report_loc = location_point_invalid(),
            .time_since_last_report_sec = 0.0f,
        },
    };
    ecs_mask[idx] |= CMP_MASK(CMP_AI_FACTS);
}

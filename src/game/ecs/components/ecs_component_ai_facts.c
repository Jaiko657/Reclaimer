#include "game/ecs/ecs_game.h"
#include "game/navigation/location_point.h"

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
        .can_see_target         = false,
        .seen_target            = ecs_null(),
        .last_seen_loc          = location_point_invalid(),
        .seen_timer             = 0.0f,
        .target                 = location_point_invalid(),
        .target_valid           = false,
        .sound_interrupt_pending = false,
        .ally_report_pending    = false,
        .ally_report_reporter   = ecs_null(),
        .ally_report_subject    = ecs_null(),
        .ally_report_loc        = location_point_invalid(),
    };
    ecs_mask[idx] |= CMP_MASK(CMP_AI_FACTS);
}

#include "game/ecs/ecs_game.h"

ecs_component_t CMP_AI_TASK_META;
cmp_ai_task_meta_t cmp_ai_task_meta[ECS_MAX_ENTITIES];

static void ecs_ai_task_meta_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_ai_task_meta[idx] = (cmp_ai_task_meta_t){0};
}

void ecs_component_ai_task_meta_register(void)
{
    CMP_AI_TASK_META = ecs_component_register("AI_TASK_META");
    ecs_register_component_destroy_hook(CMP_AI_TASK_META, ecs_ai_task_meta_on_destroy);
}

void cmp_add_ai_task_meta(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    cmp_ai_task_meta[idx] = (cmp_ai_task_meta_t){
        .policy = { .active = false },
        .status = AI_TASK_STATUS_IDLE,
        .resume_requested = false,
        .next_task = AI_TASK_NONE,
        .next_task_valid = false,
    };
    ecs_mask[idx] |= CMP_MASK(CMP_AI_TASK_META);
}

#include "game/ecs/ecs_game.h"
#if DEBUG_BUILD
#include "game/ecs/systems/ecs_ai_task_internal.h"
#endif

ecs_component_t CMP_AI_TASK;
cmp_ai_task_t cmp_ai_task[ECS_MAX_ENTITIES];

static void ecs_ai_task_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
#if DEBUG_BUILD
    ai_apply_state_reset_slot(idx);
#endif
    cmp_ai_task[idx] = (cmp_ai_task_t){0};
}

void ecs_component_ai_task_register(void)
{
    CMP_AI_TASK = ecs_component_register("AI_TASK");
    ecs_register_component_destroy_hook(CMP_AI_TASK, ecs_ai_task_on_destroy);
}

void cmp_add_ai_task(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    cmp_ai_task[idx] = (cmp_ai_task_t){
        .type = AI_TASK_NONE,
    };
    ecs_mask[idx] |= CMP_MASK(CMP_AI_TASK);
}

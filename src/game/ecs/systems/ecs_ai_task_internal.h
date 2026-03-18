#ifndef GAME_ECS_SYSTEMS_ECS_AI_TASK_INTERNAL_H
#define GAME_ECS_SYSTEMS_ECS_AI_TASK_INTERNAL_H

#include "game/ecs/ecs_game.h"

/* ai_apply_state_for_task + ai_apply_state_reset_slot exist purely to drive
   the debug task_selection transition log. In release, the per-tick state
   apply helper collapses to a static-inline no-op; the reset hook is not
   declared or called. The cache arrays backing the transition-diff logic are
   also only compiled in DEBUG_BUILD, so release carries no extra memory or
   branches either. */
#if DEBUG_BUILD
void ai_apply_state_for_task(int idx, ai_role_runtime_t* runtime, ai_task_type_t task);
void ai_apply_state_reset_slot(int idx);
#else
static inline void ai_apply_state_for_task(int idx, ai_role_runtime_t* runtime, ai_task_type_t task)
{
    (void)idx;
    (void)runtime;
    (void)task;
}
#endif

void ai_task_transition(int idx, cmp_ai_task_t* task,
                        ai_role_runtime_t* runtime, ai_task_type_t target_task,
                        const void* task_data);
ai_role_t ai_role_for_idx(int idx);
ai_task_type_t ai_default_task_for_role(ai_role_t role);

#endif

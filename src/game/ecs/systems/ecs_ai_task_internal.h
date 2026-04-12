#ifndef GAME_ECS_SYSTEMS_ECS_AI_TASK_INTERNAL_H
#define GAME_ECS_SYSTEMS_ECS_AI_TASK_INTERNAL_H

#include "game/ecs/ecs_game.h"
#include "engine/ecs/core/ecs_core.h"

/* ai_apply_state_for_task + ai_apply_state_reset_slot exist purely to drive
   the debug task_selection transition log. In release, the per-tick state
   apply helper collapses to a static-inline no-op; the reset hook is not
   declared or called. The cache arrays backing the transition-diff logic are
   also only compiled in DEBUG_BUILD, so release carries no extra memory or
   branches either. */
#if DEBUG_BUILD
void ai_apply_state_for_task(int idx, role_global_t* global, ai_task_type_t task);
void ai_apply_state_reset_slot(int idx);
#else
static inline void ai_apply_state_for_task(int idx, role_global_t* global, ai_task_type_t task)
{
    (void)idx;
    (void)global;
    (void)task;
}
#endif

void ai_task_transition(int idx, cmp_ai_task_t* task,
                        role_global_t* global, ai_task_type_t target_task,
                        const void* task_data);
role_t ai_role_for_idx(int idx);
ai_task_type_t ai_default_task_for_role(role_t role);

/* Canonical PATROL payload. Selection, execution, EMP recovery, and debug
   "set task" all share this so scan/pause/goal fields zero-initialise
   consistently. */
static inline ai_task_patrol_t ai_task_patrol_data(void)
{
    return (ai_task_patrol_t){
        .type = AI_TASK_PATROL,
        .goal_room = ROOM_ID_INVALID,
        .prev_room = ROOM_ID_INVALID,
    };
}

/* Role-specific task tick entry points. Called from sys_ai_task_selection /
   sys_ai_task_execution after the readiness gate, role dispatch owns the call. */
void ai_task_selection_drone_tick(int idx);
void ai_task_execution_drone_tick(int idx, float dt);
void ai_task_selection_thief_tick(int idx);
void ai_task_execution_thief_tick(int idx, float dt);
void ai_task_selection_mech_tick(int idx);
void ai_task_execution_mech_tick(int idx, float dt);
void ai_task_selection_guard_tick(int idx);
void ai_task_execution_guard_tick(int idx, float dt);

/* Shared patrol executor — role-agnostic, uses only global/patrol/nav data. */
void ai_task_patrol_tick(int idx, ecs_entity_t e, role_global_t* ai,
                        const cmp_ai_patrol_t* patrol, float dt);

/* Shared readiness gate for selection and execution. Both must see the same
   predicate so they never disagree about whether an entity is tickable. */
static inline bool ai_task_entity_ready(int idx)
{
    if (!ecs_alive_idx(idx)) return false;
    const ComponentMask req = CMP_MASK(CMP_AI_TASK) | CMP_MASK(CMP_ROLE)
                            | CMP_MASK(CMP_AI_FACTS)
                            | CMP_MASK(CMP_POS) | CMP_MASK(CMP_NAV_PLAN)
                            | CMP_MASK(CMP_NAV_INTENT);
    if ((ecs_mask[idx] & req) != req) return false;
    if (cmp_role[idx].role == ROLE_NONE) return false;
    if (ecs_empable_is_disabled_idx(idx)) return false;
    return true;
}

#endif

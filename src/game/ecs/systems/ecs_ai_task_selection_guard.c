#include "game/ecs/ecs_game.h"
#include "game/ecs/systems/ecs_ai_task_internal.h"
#include "game/services/navigation/location_point.h"
#include "game/ai/task_selection_debug.h"

#include "engine/ecs/core/ecs_core.h"

/* Guard selection: PATROL ↔ GUARD_ENGAGING.
   - Player visible in PATROL: enter GUARD_ENGAGING.
   - Sight lost + execution flagged lost_track: drop back to PATROL. */

static bool guard_visible_target_is_player(const cmp_ai_facts_t* facts)
{
    if (!facts->sight.visible_now || !facts->sight.visible_target_loc.has_position) {
        return false;
    }
    return ecs_role_is_player_entity(facts->sight.visible_target);
}

void ai_task_selection_guard_tick(int idx)
{
    cmp_ai_task_t* task = &cmp_ai_task[idx];
    role_global_t* global = &cmp_role[idx].global;
    const cmp_ai_facts_t* facts = &cmp_ai_facts[idx];

    if (task->type == AI_TASK_NONE) {
        ai_task_patrol_t patrol = ai_task_patrol_data();
        ai_task_transition(idx, task, global, AI_TASK_PATROL, &patrol);
    }

    switch (task->type) {
        case AI_TASK_PATROL:
            if (guard_visible_target_is_player(facts)) {
                ai_task_guard_engaging_t engage = {
                    .type = AI_TASK_GUARD_ENGAGING,
                    .target_loc = facts->sight.visible_target_loc,
                    .lost_track = false,
                };
                TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                                   "[%d] guard PATROL -> GUARD_ENGAGING", idx);
                ai_task_transition(idx, task, global, AI_TASK_GUARD_ENGAGING, &engage);
            }
            break;

        case AI_TASK_GUARD_ENGAGING:
            if (!facts->sight.visible_now && task->guard_engaging.lost_track) {
                ai_task_patrol_t patrol = ai_task_patrol_data();
                TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                                   "[%d] guard GUARD_ENGAGING -> PATROL (lost track)", idx);
                ai_task_transition(idx, task, global, AI_TASK_PATROL, &patrol);
            }
            break;

        default: {
            ai_task_patrol_t patrol = ai_task_patrol_data();
            ai_task_transition(idx, task, global, AI_TASK_PATROL, &patrol);
            break;
        }
    }
}

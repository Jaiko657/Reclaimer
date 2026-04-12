#include "game/ecs/ecs_game.h"
#include "game/ecs/systems/ecs_ai_task_internal.h"
#include "game/services/navigation/location_point.h"
#include "game/ai/task_selection_debug.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/ecs/core/ecs_core.h"

/* Drone-only policy layer:
   - Perception writes facts.
   - Selection reads facts + current task-local progress.
   - Execution owns movement/effects and task-local timers. */

role_t ai_role_for_idx(int idx)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_ROLE)) != 0) {
        return cmp_role[idx].role;
    }
    return ROLE_NONE;
}

ai_task_type_t ai_default_task_for_role(role_t role)
{
    switch (role) {
        case ROLE_DRONE:
            return AI_TASK_PATROL;
        case ROLE_THIEF:
            return AI_TASK_THIEF_PATROL;
        case ROLE_MECH:
            return AI_TASK_MECH_SLEEP;
        case ROLE_GUARD:
            return AI_TASK_PATROL;
        default:
            return AI_TASK_NONE;
    }
}

/* ai_task_patrol_data() is shared with other TUs via ecs_ai_task_internal.h. */

#if DEBUG_BUILD
static ai_task_type_t s_last_logged_task[ECS_MAX_ENTITIES];
static bool           s_last_logged_valid[ECS_MAX_ENTITIES];

void ai_apply_state_reset_slot(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    s_last_logged_task[idx] = AI_TASK_NONE;
    s_last_logged_valid[idx] = false;
}

void ai_apply_state_for_task(int idx, role_global_t* global, ai_task_type_t task)
{
    (void)global;
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;

    if (s_last_logged_valid[idx] && s_last_logged_task[idx] == task) {
        return;
    }

    if (s_last_logged_valid[idx]) {
        TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                           "[%d] task %s -> %s", idx,
                           task_selection_task_name(s_last_logged_task[idx]),
                           task_selection_task_name(task));
    } else {
        TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                           "[%d] task=%s", idx, task_selection_task_name(task));
    }

    s_last_logged_task[idx] = task;
    s_last_logged_valid[idx] = true;
}
#endif /* DEBUG_BUILD */

void ai_task_transition(int idx, cmp_ai_task_t* task,
                        role_global_t* global, ai_task_type_t target_task,
                        const void* task_data)
{
    cmp_ai_task_t next = {0};
    next.type = target_task;

    if (task_data) {
        switch (target_task) {
            case AI_TASK_PATROL:
                next.patrol = *(const ai_task_patrol_t*)task_data;
                break;
            case AI_TASK_DRONE_SPOT:
                next.spot_pause = *(const ai_task_drone_spot_pause_t*)task_data;
                break;
            case AI_TASK_DRONE_RADIO:
                next.go_to_base = *(const ai_task_drone_go_to_base_t*)task_data;
                break;
            case AI_TASK_DRONE_WAIT:
                next.wait_at_base = *(const ai_task_drone_wait_at_base_t*)task_data;
                break;
            case AI_TASK_DRONE_RETURN:
                next.return_home = *(const ai_task_drone_return_home_t*)task_data;
                break;
            case AI_TASK_THIEF_PATROL:
                next.patrol = *(const ai_task_patrol_t*)task_data;
                break;
            case AI_TASK_GO_TO_NOISE:
                next.go_to_noise = *(const ai_task_go_to_noise_t*)task_data;
                break;
            case AI_TASK_INVESTIGATE_NOISE:
                next.investigate_noise = *(const ai_task_investigate_noise_t*)task_data;
                break;
            case AI_TASK_SPOT_TARDAS:
                next.spot_tardas = *(const ai_task_spot_tardas_t*)task_data;
                break;
            case AI_TASK_APPROACH_TARDAS:
                next.approach_tardas = *(const ai_task_approach_tardas_t*)task_data;
                break;
            case AI_TASK_STEAL:
                next.steal = *(const ai_task_steal_t*)task_data;
                break;
            case AI_TASK_RUNAWAY:
                next.runaway = *(const ai_task_runaway_t*)task_data;
                break;
            case AI_TASK_THIEF_HIDEOUT_WAIT:
                next.thief_hideout_wait = *(const ai_task_thief_hideout_wait_t*)task_data;
                break;
            case AI_TASK_MECH_SLEEP:
                next.mech_sleep = *(const ai_task_mech_sleep_t*)task_data;
                break;
            case AI_TASK_MECH_GO_TO_REPORT:
                next.mech_go_to_report = *(const ai_task_mech_go_to_report_t*)task_data;
                break;
            case AI_TASK_MECH_SEARCH_REPORT:
                next.mech_search_report = *(const ai_task_mech_search_report_t*)task_data;
                break;
            case AI_TASK_MECH_ENGAGING:
                next.mech_engaging = *(const ai_task_mech_engaging_t*)task_data;
                break;
            case AI_TASK_MECH_RETURN_HOME:
                next.mech_return_home = *(const ai_task_mech_return_home_t*)task_data;
                break;
            case AI_TASK_GUARD_ENGAGING:
                next.guard_engaging = *(const ai_task_guard_engaging_t*)task_data;
                break;
            case AI_TASK_NONE:
            default:
                break;
        }
    }

    /* Mech sleep forces PHYS_STATIC in execution; restore prefab default when waking. */
    if (cmp_role[idx].role == ROLE_MECH
        && task->type == AI_TASK_MECH_SLEEP
        && target_task != AI_TASK_MECH_SLEEP
        && (ecs_mask[idx] & CMP_MASK(CMP_PHYS_BODY)) != 0) {
        cmp_phys_body[idx].type = cmp_phys_body[idx].default_type;
    }

    next.type = target_task;
    *task = next;
    ai_apply_state_for_task(idx, global, target_task);
}

void sys_ai_task_selection(float dt)
{
    (void)dt;

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ai_task_entity_ready(idx)) continue;

        switch (cmp_role[idx].role) {
            case ROLE_DRONE:
                ai_task_selection_drone_tick(idx);
                break;
            case ROLE_THIEF:
                ai_task_selection_thief_tick(idx);
                break;
            case ROLE_MECH:
                ai_task_selection_mech_tick(idx);
                break;
            case ROLE_GUARD:
                ai_task_selection_guard_tick(idx);
                break;
            default:
                break;
        }
    }
}

SYSTEMS_ADAPT_DT(sys_ai_task_selection_adapt, sys_ai_task_selection)

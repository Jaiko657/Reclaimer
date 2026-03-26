#include "game/ecs/ecs_game.h"
#include "game/ecs/systems/ecs_ai_task_internal.h"
#include "game/services/navigation/location_point.h"
#include "game/ai/task_selection_debug.h"

#include "engine/ecs/core/ecs_core.h"
#include "engine/world/world_areas.h"

static void ai_init_home_if_needed(int idx, ai_role_global_t* global)
{
    if (global->home_initialized) return;
    global->home = location_point_from_world(cmp_pos[idx].x, cmp_pos[idx].y);
    global->home_initialized = true;
}

static bool drone_task_is_phase_locked(ai_task_type_t type)
{
    return type == AI_TASK_DRONE_SPOT
        || type == AI_TASK_DRONE_RADIO
        || type == AI_TASK_DRONE_WAIT;
}

static void drone_select_spot(int idx, cmp_ai_task_t* task,
                              ai_role_global_t* global,
                              ai_role_drone_transient_t* tr,
                              const cmp_ai_facts_t* facts)
{
    location_point_t return_loc = location_point_from_world(cmp_pos[idx].x, cmp_pos[idx].y);

    /* Populate drone mission memory for the SPOT → RADIO → WAIT → RETURN chain.
       Overwrites any stale data from a prior mission (e.g. RETURN → SPOT). */
    tr->mission_active    = true;
    tr->sighted           = ecs_null();
    tr->sighted_loc       = facts->sight.visible_target_loc;
    tr->return_loc        = return_loc;
    tr->return_loc_valid  = location_point_strategic_valid(&return_loc);

    ai_task_drone_spot_pause_t spot = {
        .type             = AI_TASK_DRONE_SPOT,
        .current_time_sec = 0.0f,
        .max_time_sec     = 1.0f,
        .done_spot        = false,
    };
    TASK_SELECTION_LOG(TASK_SELECTION_LOG_DECISION,
                       "[%d] drone %s -> spot (target room=%d)",
                       idx,
                       task->type == AI_TASK_DRONE_RETURN ? "return" : "patrol",
                       (int)location_area_room_for_graph(&facts->sight.visible_target_loc.area));
    ai_task_transition(idx, task, global, AI_TASK_DRONE_SPOT, &spot);
}

/* Clear drone mission memory on any return-to-PATROL edge (arrival or abort). */
static void drone_clear_mission(ai_role_drone_transient_t* tr)
{
    tr->mission_active    = false;
    tr->sighted           = ecs_null();
    tr->sighted_loc       = location_point_invalid();
    tr->return_loc        = location_point_invalid();
    tr->return_loc_valid  = false;
}

static bool drone_base_reportable(ecs_entity_t base)
{
    int base_idx = ent_index_checked(base);
    if (base_idx < 0 || !ecs_alive_idx(base_idx)) return false;
    const ComponentMask need = CMP_MASK(CMP_SECURITY_NODE) | CMP_MASK(CMP_POS)
                             | CMP_MASK(CMP_PERCEPTION_INBOX);
    return (ecs_mask[base_idx] & need) == need;
}

static void ai_drone_policy_tick(int idx, cmp_ai_task_t* task,
                                 ai_role_global_t* global,
                                 ai_role_drone_transient_t* tr,
                                 const cmp_ai_facts_t* facts)
{
    if (task->type == AI_TASK_NONE) {
        ai_task_patrol_t patrol = ai_task_patrol_data();
        drone_clear_mission(tr);
        ai_task_transition(idx, task, global, AI_TASK_PATROL, &patrol);
    }

    /* A fresh sight fact during PATROL or RETURN starts a new mission. SPOT /
       RADIO / WAIT are phase-locked to their current target. */
    if ((task->type == AI_TASK_PATROL || task->type == AI_TASK_DRONE_RETURN)
        && facts->sight.visible_now
        && facts->sight.visible_target_loc.has_position) {
        drone_select_spot(idx, task, global, tr, facts);
        return;
    }

    if (task->type == AI_TASK_DRONE_SPOT && task->spot_pause.done_spot) {
        if (drone_base_reportable(tr->base)) {
            ai_task_drone_go_to_base_t radio = { .type = AI_TASK_DRONE_RADIO };
            TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION, "[%d] drone SPOT -> RADIO", idx);
            ai_task_transition(idx, task, global, AI_TASK_DRONE_RADIO, &radio);
        } else {
            ai_task_patrol_t patrol = ai_task_patrol_data();
            drone_clear_mission(tr);
            TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                               "[%d] drone SPOT -> PATROL (no base)", idx);
            ai_task_transition(idx, task, global, AI_TASK_PATROL, &patrol);
        }
        return;
    }

    if (task->type == AI_TASK_DRONE_RADIO) {
        /* Base gone or not reportable (e.g. destroyed mid-run): abort mission. */
        if (!drone_base_reportable(tr->base)) {
            ai_task_patrol_t patrol = ai_task_patrol_data();
            drone_clear_mission(tr);
            TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                               "[%d] drone RADIO -> PATROL (base invalid)", idx);
            ai_task_transition(idx, task, global, AI_TASK_PATROL, &patrol);
            return;
        }
        if (task->go_to_base.done_radio) {
            ai_task_drone_wait_at_base_t wait = {
                .type = AI_TASK_DRONE_WAIT,
                .current_time_sec = 0.0f,
                .max_time_sec = 20.0f,
                .done_wait = false,
            };
            TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                               "[%d] drone RADIO -> WAIT (report sent)", idx);
            ai_task_transition(idx, task, global, AI_TASK_DRONE_WAIT, &wait);
            return;
        }
    }

    if (task->type == AI_TASK_DRONE_WAIT && task->wait_at_base.done_wait) {
        if (tr->return_loc_valid) {
            ai_task_drone_return_home_t ret = { .type = AI_TASK_DRONE_RETURN };
            /* Mission is no longer locked once we're heading home: a fresh
               sight fact during RETURN may start a new mission (which will
               overwrite tr->sighted/_loc/return_loc). Keep return_loc for
               execution to navigate by. */
            tr->mission_active = false;
            tr->sighted        = ecs_null();
            tr->sighted_loc    = location_point_invalid();
            TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION, "[%d] drone WAIT -> RETURN", idx);
            ai_task_transition(idx, task, global, AI_TASK_DRONE_RETURN, &ret);
        } else {
            ai_task_patrol_t patrol = ai_task_patrol_data();
            drone_clear_mission(tr);
            TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                               "[%d] drone WAIT -> PATROL (no return location)", idx);
            ai_task_transition(idx, task, global, AI_TASK_PATROL, &patrol);
        }
        return;
    }

    if (task->type == AI_TASK_DRONE_RETURN) {
        if (!tr->return_loc_valid) {
            ai_task_patrol_t patrol = ai_task_patrol_data();
            drone_clear_mission(tr);
            TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                               "[%d] drone RETURN -> PATROL (return invalid)", idx);
            ai_task_transition(idx, task, global, AI_TASK_PATROL, &patrol);
            return;
        }
        if (task->return_home.arrived) {
            ai_task_patrol_t patrol = ai_task_patrol_data();
            drone_clear_mission(tr);
            TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                               "[%d] drone RETURN -> PATROL (arrived)", idx);
            ai_task_transition(idx, task, global, AI_TASK_PATROL, &patrol);
            return;
        }
    }

    if (!drone_task_is_phase_locked(task->type) && task->type != AI_TASK_PATROL
        && task->type != AI_TASK_DRONE_RETURN) {
        ai_task_patrol_t patrol = ai_task_patrol_data();
        drone_clear_mission(tr);
        ai_task_transition(idx, task, global, AI_TASK_PATROL, &patrol);
    }
}

void ai_task_selection_drone_tick(int idx)
{
    cmp_ai_task_t* task = &cmp_ai_task[idx];
    ai_role_global_t* global = &cmp_ai_role[idx].global;
    ai_role_drone_transient_t* tr = &cmp_ai_role[idx].transient.drone;
    const cmp_ai_facts_t* facts = &cmp_ai_facts[idx];

    ai_init_home_if_needed(idx, global);
    ai_drone_policy_tick(idx, task, global, tr, facts);
    ai_apply_state_for_task(idx, global, task->type);
}

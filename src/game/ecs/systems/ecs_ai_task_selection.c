#include "game/ecs/ecs_game.h"
#include "game/ecs/systems/ecs_ai_task_internal.h"
#include "game/services/navigation/location_point.h"
#include "game/ai/task_selection_debug.h"
#include "game/awareness_indicator/awareness_indicator.h"

#include "engine/ecs/core/ecs_core.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/world/world_areas.h"

/* Policy layer:
   - Reads role + current facts.
   - Chooses which task variant should be active this tick.
   - Does not write facts; perception owns live knowledge. */

ai_role_t ai_role_for_idx(int idx)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_AI_ROLE)) != 0) {
        return cmp_ai_role[idx].role;
    }
    return AI_ROLE_NONE;
}

ai_task_type_t ai_default_task_for_role(ai_role_t role)
{
    return role == AI_ROLE_MECH ? AI_TASK_IDLE : AI_TASK_PATROL;
}

static ai_task_basic_t ai_task_basic_goal(ai_task_type_t type, location_point_t goal)
{
    ai_task_basic_t basic = {
        .type = type,
        .goal = goal,
        .goal_valid = location_point_strategic_valid(&goal),
        .timer_sec = 0.0f,
    };
    switch (type) {
        case AI_TASK_SUSPICIOUS:
            basic.duration_sec = 0.35f;
            break;
        case AI_TASK_INVESTIGATE:
            basic.duration_sec = 8.0f;
            break;
        default:
            basic.duration_sec = 0.0f;
            break;
    }
    return basic;
}

static ai_task_patrol_t ai_task_patrol_data(ecs_entity_t base)
{
    return (ai_task_patrol_t){
        .type = AI_TASK_PATROL,
        .base = base,
        .goal_room = ROOM_ID_INVALID,
        .prev_room = ROOM_ID_INVALID,
        .scan_room = ROOM_ID_INVALID,
    };
}

static ecs_entity_t drone_task_base(const cmp_ai_task_t* task)
{
    if (!task) return ecs_null();
    switch (task->type) {
        case AI_TASK_DRONE_SPOT:
            return task->spot_pause.base;
        case AI_TASK_DRONE_RADIO:
            return task->go_to_base.base;
        case AI_TASK_DRONE_WAIT:
            return task->wait_at_base.base;
        case AI_TASK_DRONE_RETURN:
            return task->return_home.base;
        case AI_TASK_PATROL:
        case AI_TASK_DRONE_PATROL:
            return task->patrol.base;
        default:
            return ecs_null();
    }
}

#if DEBUG_BUILD
/* Tracks the last task we emitted a transition log for, per entity slot.
   ai_apply_state_for_task is called every tick by the selection and execution
   systems regardless of whether the task actually changed; logging every call
   floods the debug log ring buffer with redundant entries. We compare against
   this cache and only emit a line when the task type differs from the one we
   last logged for that slot. Slots are reset by ai_apply_state_reset_slot
   whenever an entity slot is recycled so a new entity doesn't
   inherit a stale "previous task".

   In release builds ai_apply_state_for_task and ai_apply_state_reset_slot are
   static-inline no-ops defined in ecs_ai_task_internal.h, so the cache
   arrays and all of this logic disappear entirely from the release binary. */
static ai_task_type_t s_last_logged_task[ECS_MAX_ENTITIES];
static bool           s_last_logged_valid[ECS_MAX_ENTITIES];

void ai_apply_state_reset_slot(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    s_last_logged_task[idx] = AI_TASK_NONE;
    s_last_logged_valid[idx] = false;
}

void ai_apply_state_for_task(int idx, ai_role_runtime_t* runtime, ai_task_type_t task)
{
    (void)runtime;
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
                        ai_role_runtime_t* runtime, ai_task_type_t target_task,
                        const void* task_data)
{
    cmp_ai_task_t next = {0};
    next.type = target_task;

    if (task_data) {
        switch (target_task) {
            case AI_TASK_PATROL:
                next.patrol = *(const ai_task_patrol_t*)task_data;
                break;
            case AI_TASK_SEARCH:
                next.search = *(const ai_task_search_t*)task_data;
                break;
            case AI_TASK_THIEF_APPROACH:
            case AI_TASK_THIEF_STEAL:
            case AI_TASK_THIEF_HIDE:
                next.thief = *(const ai_task_thief_t*)task_data;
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
            case AI_TASK_MECH_WAIT:
            case AI_TASK_MECH_HUNT:
                next.mech = *(const ai_task_mech_t*)task_data;
                break;
            case AI_TASK_SUSPICIOUS:
            case AI_TASK_INVESTIGATE:
            case AI_TASK_ENGAGE:
            case AI_TASK_RETURN_HOME:
            case AI_TASK_IDLE:
            case AI_TASK_NONE:
            case AI_TASK_THIEF_PATROL:
            case AI_TASK_DRONE_PATROL:
            default:
                next.basic = *(const ai_task_basic_t*)task_data;
                break;
        }
    }

    next.type = target_task;
    *task = next;
    ai_apply_state_for_task(idx, runtime, target_task);
}

static void ai_init_home_if_needed(int idx, ai_role_runtime_t* runtime)
{
    if (runtime->home_initialized) return;

    runtime->home = location_point_from_world(cmp_pos[idx].x, cmp_pos[idx].y);
    runtime->home_initialized = true;
}

static bool ai_task_ignores_sound(ai_task_type_t type)
{
    switch (type) {
        case AI_TASK_THIEF_STEAL:
        case AI_TASK_THIEF_HIDE:
        case AI_TASK_DRONE_SPOT:
        case AI_TASK_DRONE_RADIO:
        case AI_TASK_DRONE_WAIT:
        case AI_TASK_DRONE_RETURN:
            return true;
        default:
            return false;
    }
}

static ecs_entity_t ai_find_tardas_near(const location_point_t* loc)
{
    if (!loc || !loc->has_position) return ecs_null();
    const float k_tardas_lock_radius_px = 24.0f;
    const float k_r2 = k_tardas_lock_radius_px * k_tardas_lock_radius_px;

    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        const ComponentMask req = CMP_MASK(CMP_TARDAS) | CMP_MASK(CMP_POS);
        if ((ecs_mask[i] & req) != req) continue;
        float dx = cmp_pos[i].x - loc->x;
        float dy = cmp_pos[i].y - loc->y;
        if (dx * dx + dy * dy <= k_r2) {
            return handle_from_index(i);
        }
    }
    return ecs_null();
}

static ai_task_basic_t ai_mech_start_report_mission(ai_role_runtime_t* runtime,
                                                    const location_point_t* report_loc)
{
    if (!runtime || !report_loc || !location_point_strategic_valid(report_loc)) {
        return ai_task_basic_goal(AI_TASK_INVESTIGATE, location_point_invalid());
    }
    ai_task_basic_t investigate = ai_task_basic_goal(AI_TASK_INVESTIGATE, *report_loc);
    runtime->mech_mission_active = true;
    runtime->mech_origin_report_loc = *report_loc;
    runtime->mech_origin_room_id = (int)location_area_room_for_graph(&report_loc->area);
    runtime->mech_origin_room_visited = false;
    return investigate;
}

static void ai_mech_update_origin_progress(int idx, const cmp_ai_task_t* task,
                                           ai_role_runtime_t* runtime)
{
    if (!task || !runtime || !runtime->mech_mission_active
        || runtime->mech_origin_room_visited) return;
    if (task->type != AI_TASK_INVESTIGATE && task->type != AI_TASK_SEARCH) return;
    if ((ecs_mask[idx] & CMP_MASK(CMP_POS)) == 0) return;

    room_id_t rid = ROOM_ID_INVALID;
    world_areas_point_kind_t kind = world_areas_room_at_point(cmp_pos[idx].x, cmp_pos[idx].y, &rid);
    if (kind == WORLD_AREAS_POINT_IN_ROOM && (int)rid == runtime->mech_origin_room_id) {
        runtime->mech_origin_room_visited = true;
    }
}

static bool ai_task_is_engaged(ai_task_type_t type)
{
    switch (type) {
        case AI_TASK_ENGAGE:
        case AI_TASK_THIEF_APPROACH:
        case AI_TASK_THIEF_STEAL:
        case AI_TASK_THIEF_HIDE:
        case AI_TASK_DRONE_SPOT:
            return true;
        default:
            return false;
    }
}

static void ai_policy_tick(int idx, cmp_ai_task_t* task,
                           ai_role_runtime_t* runtime, const cmp_ai_facts_t* facts)
{
    ai_role_t role = ai_role_for_idx(idx);

    if (task->type == AI_TASK_NONE) {
        if (ai_default_task_for_role(role) == AI_TASK_PATROL) {
            ai_task_patrol_t patrol = ai_task_patrol_data(drone_task_base(task));
            ai_task_transition(idx, task, runtime, AI_TASK_PATROL, &patrol);
        } else {
            ai_task_transition(idx, task, runtime, ai_default_task_for_role(role), NULL);
        }
    }

    if (role == AI_ROLE_MECH) {
        ai_mech_update_origin_progress(idx, task, runtime);

        if (facts->report.reported_now && location_point_strategic_valid(&facts->report.report_loc)) {
            ai_task_basic_t investigate;
            if (!runtime->mech_mission_active) {
                investigate = ai_mech_start_report_mission(runtime, &facts->report.report_loc);
            } else {
                investigate = ai_task_basic_goal(AI_TASK_INVESTIGATE, facts->report.report_loc);
            }
            awareness_indicator_push_mech_report(handle_from_index(idx));
            ai_task_transition(idx, task, runtime, AI_TASK_INVESTIGATE, &investigate);
            return;
        }

        if (task->type == AI_TASK_IDLE) {
            return; /* asleep: ignore hearing/sight until report arrives */
        }

        if ((task->type == AI_TASK_INVESTIGATE || task->type == AI_TASK_SEARCH || task->type == AI_TASK_RETURN_HOME)
            && facts->sight.visible_now
            && facts->sight.visible_target_loc.has_position) {
            /* Facts are re-evaluated every tick, so reacquiring sight cleanly
               interrupts investigate/search/return and re-enters engage. */
            ai_task_basic_t engage =
                ai_task_basic_goal(AI_TASK_ENGAGE, facts->sight.visible_target_loc);
            ai_task_transition(idx, task, runtime, AI_TASK_ENGAGE, &engage);
            return;
        }

        if ((task->type == AI_TASK_INVESTIGATE || task->type == AI_TASK_SEARCH || task->type == AI_TASK_RETURN_HOME)
            && facts->hearing.heard_now
            && location_point_strategic_valid(&facts->hearing.heard_loc)) {
            ai_task_basic_t investigate =
                ai_task_basic_goal(AI_TASK_INVESTIGATE, facts->hearing.heard_loc);
            ai_task_transition(idx, task, runtime, AI_TASK_INVESTIGATE, &investigate);
            return;
        }

        return;
    }

    if (facts->hearing.heard_now
        && !ai_task_ignores_sound(task->type)
        && !ai_task_is_engaged(task->type)
        && location_point_strategic_valid(&facts->hearing.heard_loc)) {
        ai_task_basic_t investigate =
            ai_task_basic_goal(AI_TASK_INVESTIGATE, facts->hearing.heard_loc);
        ai_task_transition(idx, task, runtime, AI_TASK_INVESTIGATE, &investigate);
        return;
    }

    if (role == AI_ROLE_THIEF
        && task->type != AI_TASK_THIEF_APPROACH
        && task->type != AI_TASK_THIEF_STEAL
        && task->type != AI_TASK_THIEF_HIDE
        && facts->sight.visible_now) {
        ecs_entity_t seen_tardas = ai_find_tardas_near(&facts->sight.visible_target_loc);
        if (ent_index_checked(seen_tardas) >= 0) {
            ai_task_thief_t thief = {
                .type = AI_TASK_THIEF_APPROACH,
                .target = seen_tardas,
            };
            ai_task_transition(idx, task, runtime, AI_TASK_THIEF_APPROACH, &thief);
            return;
        }
    }

    if (role == AI_ROLE_DRONE) {
        const bool drone_can_interrupt_for_report =
            task->type == AI_TASK_PATROL || task->type == AI_TASK_DRONE_RETURN;
        if (drone_can_interrupt_for_report && facts->sight.visible_now) {
            location_point_t return_loc =
                location_point_from_world(cmp_pos[idx].x, cmp_pos[idx].y);
            ai_task_drone_spot_pause_t spot = {
                .type = AI_TASK_DRONE_SPOT,
                .base = drone_task_base(task),
                .sighted = ecs_null(),
                .sighted_loc = facts->sight.visible_target_loc,
                .return_loc = return_loc,
                .return_loc_valid = location_point_strategic_valid(&return_loc),
                .timer_sec = 0.0f,
                .duration_sec = 1.0f,
            };
            TASK_SELECTION_LOG(TASK_SELECTION_LOG_DECISION,
                               "[%d] drone %s -> spot (target room=%d)",
                               idx,
                               task->type == AI_TASK_DRONE_RETURN ? "return" : "patrol",
                               (int)location_area_room_for_graph(&facts->sight.visible_target_loc.area));
            ai_task_transition(idx, task, runtime, AI_TASK_DRONE_SPOT, &spot);
            return;
        }
    }

    if (role != AI_ROLE_THIEF && role != AI_ROLE_DRONE && facts->sight.visible_now) {
        if (task->type != AI_TASK_ENGAGE) {
            ai_task_transition(idx, task, runtime, AI_TASK_ENGAGE, NULL);
            return;
        }
    }
}

static void sys_ai_base_forward_reports(void)
{
    for (int bidx = 0; bidx < ECS_MAX_ENTITIES; ++bidx) {
        if (!ecs_alive_idx(bidx)) continue;
        const ComponentMask req = CMP_MASK(CMP_AI_BASE) | CMP_MASK(CMP_PERCEPTION_INBOX);
        if ((ecs_mask[bidx] & req) != req) continue;

        perception_event_t ev;
        while (cmp_perception_inbox_pop(bidx, &ev)) {
            if (ev.type != PERCEPT_EVENT_ALLY_REPORT) continue;

            const ComponentMask mech_req = CMP_MASK(CMP_AI_ROLE) | CMP_MASK(CMP_PERCEPTION_INBOX)
                                         | CMP_MASK(CMP_POS);
            int mech_idx = ent_index_checked(cmp_ai_base[bidx].mech_handle);
            if (mech_idx < 0 || !ecs_alive_idx(mech_idx)
                || (ecs_mask[mech_idx] & mech_req) != mech_req) {
                continue;
            }
            if (cmp_ai_role[mech_idx].role != AI_ROLE_MECH) {
                continue;
            }

            (void)cmp_perception_inbox_push(mech_idx, &ev);
        }
    }
}

static bool ai_task_entity_ready(int idx)
{
    if (!ecs_alive_idx(idx)) return false;
    const ComponentMask req = CMP_MASK(CMP_AI_TASK) | CMP_MASK(CMP_AI_ROLE)
                            | CMP_MASK(CMP_AI_FACTS)
                            | CMP_MASK(CMP_POS) | CMP_MASK(CMP_NAV_PLAN)
                            | CMP_MASK(CMP_NAV_INTENT);
    if ((ecs_mask[idx] & req) != req) return false;
    if (ecs_empable_is_disabled_idx(idx)) return false;
    return true;
}

void sys_ai_task_selection(float dt)
{
    (void)dt;

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ai_task_entity_ready(idx)) continue;

        cmp_ai_task_t* task = &cmp_ai_task[idx];
        ai_role_runtime_t* runtime = &cmp_ai_role[idx].runtime;
        const cmp_ai_facts_t* facts = &cmp_ai_facts[idx];

        ai_init_home_if_needed(idx, runtime);

        /* Read the latest fact snapshot and decide which task should own
           execution this tick. */
        ai_policy_tick(idx, task, runtime, facts);
        ai_apply_state_for_task(idx, runtime, task->type);
    }

    sys_ai_base_forward_reports();
}

SYSTEMS_ADAPT_DT(sys_ai_task_selection_adapt, sys_ai_task_selection)

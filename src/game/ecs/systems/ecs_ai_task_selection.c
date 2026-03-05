#include "game/ecs/ecs_game.h"
#include "game/navigation/location_point.h"
#include "game/ai/ai_debug.h"
#include "game/awareness_indicator/awareness_indicator.h"

#include "engine/ecs/ecs_core.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/world/world_areas.h"

static bool task_policy_blocks_event(int idx, perception_event_mask_t mask)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_AI_TASK_META)) == 0) return false;
    const ai_task_policy_t* pol = &cmp_ai_task_meta[idx].policy;
    return pol->active && (pol->blocked_mask & mask) != 0;
}

ai_role_t ai_role_for_idx(int idx)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_AI_ROLE)) != 0) {
        return cmp_ai_role[idx].role;
    }
    return AI_ROLE_GUARD;
}

ai_task_type_t ai_default_task_for_role(ai_role_t role)
{
    return role == AI_ROLE_MECH ? AI_TASK_IDLE : AI_TASK_PATROL;
}

static ai_state_t ai_state_for_task(ai_task_type_t task)
{
    switch (task) {
        case AI_TASK_IDLE:
            return AI_STATE_IDLE;
        case AI_TASK_PATROL:
            return AI_STATE_PATROL;
        case AI_TASK_SUSPICIOUS:
            return AI_STATE_SUSPICIOUS;
        case AI_TASK_INVESTIGATE:
        case AI_TASK_DRONE_RADIO:
        case AI_TASK_DRONE_WAIT:
        case AI_TASK_DRONE_RETURN:
            return AI_STATE_INVESTIGATING;
        case AI_TASK_SEARCH:
            return AI_STATE_SEARCHING;
        case AI_TASK_RETURN_HOME:
            return AI_STATE_RETURNING;
        case AI_TASK_ENGAGE:
        case AI_TASK_THIEF_APPROACH:
        case AI_TASK_THIEF_STEAL:
        case AI_TASK_THIEF_HIDE:
        case AI_TASK_DRONE_SPOT:
            return AI_STATE_ENGAGED;
        default:
            return AI_STATE_IDLE;
    }
}

void ai_apply_state_for_task(int idx, cmp_ai_state_t* ai, cmp_ai_facts_t* facts,
                             ai_task_type_t task)
{
    ai_state_t new_state = ai_state_for_task(task);
    if (ai->state == new_state) return;

#if DEBUG_BUILD
    AI_LOG(AI_LOG_TRANSITION,
           "[%d] %d -> %d via task=%d",
           idx, (int)ai->state, (int)new_state, (int)task);
#else
    (void)idx;
#endif

    ai->prev_state  = ai->state;
    ai->state       = new_state;
    ai->state_timer = 0.0f;

    if (new_state != AI_STATE_SEARCHING) {
        ai->search_goal_active = false;
        ai->search_point_index = 0;
    }
    if (new_state != AI_STATE_PATROL) {
        ai->patrol_goal_active = false;
        ai->patrol_pause_timer = 0.0f;
    }
    if (new_state != AI_STATE_ENGAGED) {
        facts->seen_timer = 0.0f;
    }
}

void ai_task_switch(int idx, cmp_ai_task_t* task, cmp_ai_task_meta_t* meta,
                    cmp_ai_state_t* ai, cmp_ai_facts_t* facts, ai_task_type_t next_task)
{
    if (task->type == next_task) {
        ai_apply_state_for_task(idx, ai, facts, next_task);
        return;
    }

    task->type = next_task;
    meta->status = AI_TASK_STATUS_IDLE;
    meta->resume_requested = false;
    meta->next_task = AI_TASK_NONE;
    meta->next_task_valid = false;
    ai_apply_state_for_task(idx, ai, facts, next_task);
}

static void ai_init_home_if_needed(int idx, cmp_ai_state_t* ai)
{
    if (ai->home_initialized) return;

    ai->home_x = cmp_pos[idx].x;
    ai->home_y = cmp_pos[idx].y;
    {
        room_id_t hr = ROOM_ID_INVALID;
        world_areas_point_kind_t hk =
            world_areas_room_at_point(ai->home_x, ai->home_y, &hr);
        if (hk == WORLD_AREAS_POINT_IN_ROOM)
            ai->home_room = (int)hr;
        else
            ai->home_room = -1;
    }
    if (ai->home_room < 0) {
        const area_door_t* hd = world_areas_door_at_point(ai->home_x, ai->home_y);
        if (hd)
            ai->home_room = hd->room_a;
    }
    ai->home_initialized = true;
}

static void ai_policy_consume_default_completion(int idx, cmp_ai_task_t* task,
                                                 cmp_ai_task_meta_t* meta,
                                                 cmp_ai_state_t* ai, cmp_ai_facts_t* facts,
                                                 ai_role_t role)
{
    if (meta->status != AI_TASK_STATUS_COMPLETED) return;

    if (meta->next_task_valid) {
        ai_task_switch(idx, task, meta, ai, facts, meta->next_task);
        return;
    }

    switch (task->type) {
        case AI_TASK_SUSPICIOUS:
            if (facts->target_valid) {
                ai_task_switch(idx, task, meta, ai, facts, AI_TASK_INVESTIGATE);
            } else {
                ai_task_switch(idx, task, meta, ai, facts, ai_default_task_for_role(role));
            }
            return;

        case AI_TASK_INVESTIGATE:
        case AI_TASK_SEARCH:
            ai_task_switch(idx, task, meta, ai, facts, AI_TASK_RETURN_HOME);
            return;

        case AI_TASK_RETURN_HOME:
            ai_task_switch(idx, task, meta, ai, facts, ai_default_task_for_role(role));
            return;

        case AI_TASK_IDLE:
        case AI_TASK_PATROL:
        case AI_TASK_ENGAGE:
        default:
            ai_task_switch(idx, task, meta, ai, facts, ai_default_task_for_role(role));
            return;
    }
}

static void ai_policy_tick(int idx, cmp_ai_task_t* task, cmp_ai_task_meta_t* meta,
                           cmp_ai_state_t* ai, cmp_ai_facts_t* facts)
{
    ai_role_t role = ai_role_for_idx(idx);

    if (task->type == AI_TASK_NONE) {
        ai_task_switch(idx, task, meta, ai, facts, ai_default_task_for_role(role));
    }

    ai_policy_consume_default_completion(idx, task, meta, ai, facts, role);

    if (role == AI_ROLE_MECH && facts->ally_report_pending &&
        location_point_strategic_valid(&facts->ally_report_loc)) {
        facts->target = facts->ally_report_loc;
        facts->target_valid = true;
        facts->ally_report_pending = false;
        awareness_indicator_push_mech_report(handle_from_index(idx));
        ai_task_switch(idx, task, meta, ai, facts, AI_TASK_INVESTIGATE);
        return;
    }

    if (facts->sound_interrupt_pending) {
        bool blocked = task_policy_blocks_event(idx, PERCEPT_MASK_SOUND);
        if (!blocked && ai->state != AI_STATE_ENGAGED) {
            facts->target = facts->sound_interrupt_loc;
            facts->target_valid = location_point_strategic_valid(&facts->target);
            ai_task_switch(idx, task, meta, ai, facts, AI_TASK_INVESTIGATE);
            facts->sound_interrupt_pending = false;
            return;
        }
        facts->sound_interrupt_pending = false;
    }

    if (role == AI_ROLE_THIEF && task->type == AI_TASK_PATROL && facts->can_see_target) {
        int seen_idx = ent_index_checked(facts->seen_target);
        if (seen_idx >= 0 && ecs_alive_idx(seen_idx)
            && (ecs_mask[seen_idx] & CMP_MASK(CMP_TARDAS)) != 0) {
            task->thief.type = AI_TASK_THIEF_APPROACH;
            task->thief.target = facts->seen_target;
            meta->status = AI_TASK_STATUS_IDLE;
            ai_apply_state_for_task(idx, ai, facts, AI_TASK_THIEF_APPROACH);
            return;
        }
    }

    if (role == AI_ROLE_DRONE && task->type == AI_TASK_PATROL
        && facts->can_see_target && !task_policy_blocks_event(idx, PERCEPT_MASK_SIGHT)) {
        ai_task_drone_t* drone = &task->drone;
        if (drone->report_cooldown_sec <= 0.0f && !drone->report_latched) {
            drone->type = AI_TASK_DRONE_SPOT;
            drone->sighted = facts->seen_target;
            drone->sighted_loc = facts->last_seen_loc;
            drone->report_latched = true;
            drone->spot_timer_sec = 0.0f;
            meta->status = AI_TASK_STATUS_IDLE;
            ai_apply_state_for_task(idx, ai, facts, AI_TASK_DRONE_SPOT);
            return;
        }
    }

    if (role != AI_ROLE_THIEF && role != AI_ROLE_DRONE
        && facts->can_see_target && !task_policy_blocks_event(idx, PERCEPT_MASK_SIGHT)) {
        if (task->type != AI_TASK_ENGAGE) {
            ai_task_switch(idx, task, meta, ai, facts, AI_TASK_ENGAGE);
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

            const ComponentMask mech_req = CMP_MASK(CMP_AI_STATE) | CMP_MASK(CMP_AI_ROLE)
                                         | CMP_MASK(CMP_PERCEPTION_INBOX) | CMP_MASK(CMP_POS);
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
    const ComponentMask req = CMP_MASK(CMP_AI_TASK) | CMP_MASK(CMP_AI_STATE)
                            | CMP_MASK(CMP_AI_FACTS) | CMP_MASK(CMP_AI_TASK_META)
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
        cmp_ai_task_meta_t* meta = &cmp_ai_task_meta[idx];
        cmp_ai_state_t* ai = &cmp_ai_state[idx];
        cmp_ai_facts_t* facts = &cmp_ai_facts[idx];

        ai_init_home_if_needed(idx, ai);

        if (facts->target_valid && !location_point_strategic_valid(&facts->target)
            && facts->target.has_position) {
            facts->target.area = world_areas_location_at_point(facts->target.x, facts->target.y);
            facts->target_valid = location_point_strategic_valid(&facts->target);
        }

        ai_policy_tick(idx, task, meta, ai, facts);
        ai_apply_state_for_task(idx, ai, facts, task->type);
    }

    sys_ai_base_forward_reports();
}

SYSTEMS_ADAPT_DT(sys_ai_task_selection_adapt, sys_ai_task_selection)
